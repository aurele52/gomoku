#include <utility>
#include "parallel/ParallelConfig.hpp"
#include "game/Game.hpp"
#include "diagnostics/SearchTrace.hpp"
#include "search/Search.hpp"
#include <cstdint>
#include <memory>
#include <ratio>

#include "parallel/Parallel.hpp"
#include "parallel/Affinity.hpp"
#include "parallel/Common.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <exception>
#include <stdexcept>
#include <thread>
#include <vector>

namespace {

using Clock = std::chrono::steady_clock;

thread_local bool workerActive = false;
thread_local unsigned workerId = 0;

thread_local const std::atomic<bool>* cancellationSignal = nullptr;

constexpr std::size_t ROOT_ORDER_WINDOW = 24;
constexpr std::size_t INTERNAL_ORDER_WINDOW = 12;
constexpr int INTERNAL_ORDER_PLY = 2;
constexpr int PROTECTED_PRIORITY = 2500;

class WorkerScope {
public:
    WorkerScope(unsigned id, const std::atomic<bool>* signal) noexcept
        : oldActive_(workerActive), oldId_(workerId), oldSignal_(cancellationSignal) {
        workerActive = true;
        workerId = id;
        cancellationSignal = signal;
    }

    ~WorkerScope() noexcept {
        workerActive = oldActive_;
        workerId = oldId_;
        cancellationSignal = oldSignal_;
    }

    WorkerScope(const WorkerScope&) = delete;
    WorkerScope& operator=(const WorkerScope&) = delete;

private:
    bool oldActive_;
    unsigned oldId_;
    const std::atomic<bool>* oldSignal_;
};

unsigned requestedThreads() {
    return GomokuParallel::configuration.threads;
}

void rotateCandidates(std::vector<Move>& moves, const std::vector<int>& priorities,
                      std::size_t end) {
    if (end <= 2)
        return;

    std::size_t first = 1;

    while (first < end) {
        if (priorities[first] >= PROTECTED_PRIORITY) {
            ++first;
            continue;
        }

        std::size_t last = first + 1;

        while (last < end && priorities[last] < PROTECTED_PRIORITY)
            ++last;

        const std::size_t count = last - first;

        if (count >= 2) {
            const std::size_t shift = 1 + (workerId - 1) % (count - 1);

            std::rotate(moves.begin() + first, moves.begin() + first + shift, moves.begin() + last);
        }

        first = last;
    }
}

std::size_t selectWorker(const ParallelSearch::LazyResult& result) {
    auto eligible = [&](std::size_t id) {
        const auto& w = result.workers[id];

        return !result.workerCancelled[id] && w.reachedDepth > 0 && w.move.x >= 0 &&
               w.move.x < Game::SIZE && w.move.y >= 0 && w.move.y < Game::SIZE;
    };

    constexpr int mateThreshold = 999999000;

    const auto& primary = result.workers.front();

    if (eligible(0) && (primary.score >= mateThreshold || primary.score <= -mateThreshold))
        return 0;

    std::size_t selected = 0;
    int deepest = 0;

    for (std::size_t id = 0; id < result.workers.size(); ++id) {
        if (eligible(id) && result.workers[id].reachedDepth > deepest) {
            selected = id;
            deepest = result.workers[id].reachedDepth;
        }
    }

    return selected;
}

} // namespace

bool ParallelSearch::inLazyWorker() noexcept {
    return workerActive;
}

bool ParallelSearch::primaryLazyWorker() noexcept {
    return workerActive && workerId == 0;
}

bool ParallelSearch::lazyCancellationRequested() noexcept {
    return cancellationSignal && cancellationSignal->load(std::memory_order_relaxed);
}

bool ParallelSearch::lazyIterationEnabled(int depth, int target) {
    if (!workerActive || workerId == 0 || depth <= 1 || depth == target)
        return true;

    return depth % 2 == static_cast<int>(workerId % 2);
}

bool ParallelSearch::lazyRootOrderingEnabled() noexcept {
    return workerActive && workerId != 0;
}

bool ParallelSearch::lazyInternalOrderingEnabled(int ply, int depth) noexcept {
    return lazyRootOrderingEnabled() && ply >= 1 && ply <= INTERNAL_ORDER_PLY && depth >= 3;
}

std::size_t ParallelSearch::lazyInternalOrderingWindow() noexcept {
    return INTERNAL_ORDER_WINDOW;
}

void ParallelSearch::diversifyRoot(std::vector<Move>& moves, const std::vector<int>& priorities,
                                   std::size_t searchCount) {
    if (!lazyRootOrderingEnabled())
        return;

    if (searchCount > moves.size() || priorities.size() != moves.size())
        throw std::logic_error("Invalid Lazy root ordering input");

    rotateCandidates(moves, priorities, std::min(searchCount, ROOT_ORDER_WINDOW));
}

void ParallelSearch::diversifyInternal(std::vector<Move>& moves,
                                       const std::vector<int>& priorities) {
    if (!lazyRootOrderingEnabled())
        return;

    const auto end = std::min(moves.size(), INTERNAL_ORDER_WINDOW);

    if (end <= 4)
        return;

    if (priorities.size() != moves.size())
        throw std::logic_error("Invalid internal priority vector");

    rotateCandidates(moves, priorities, end);
}

bool ParallelSearch::tryLazyTimed(const Search& reference, const Game& game, int player,
                                  int budgetMs, SearchResult& result) {
    if (inLazyWorker() || game.winner != 0 || (player != 1 && player != 2))
        return false;

    result = lazyTimed(reference, game, player, requestedThreads(), std::max(1, budgetMs)).selected;

    return true;
}

ParallelSearch::LazyResult ParallelSearch::lazyTimed(const Search& reference, const Game& game,
                                                     int player, unsigned threads, int budgetMs) {
    if (threads < 1 || threads > 20 || budgetMs < 1 || (player != 1 && player != 2) ||
        reference.depth_ < 1 || reference.depth_ > 127)
        throw std::invalid_argument("Invalid Lazy SMP parameters");

    if (reference.deadlineActive_ || reference.iterating_ || inLazyWorker())
        throw std::logic_error("Nested Lazy SMP search");

    const auto started = Clock::now();

    const auto deadline = started + std::chrono::milliseconds(budgetMs);

    // Every search owns its shared TT.
    // Its lifetime exceeds the lifetime of every worker.

    std::unique_ptr<SharedTranspositionTable> shared;

    if (reference.useTT_)
        shared = std::make_unique<SharedTranspositionTable>(2);

    LazyResult result;

    result.workers.resize(threads);

    std::vector<SearchTrace> traces(reference.inspection_ ? threads : 0);
    result.workerCancelled.resize(threads, 0);
    result.workerCooperativeStops.resize(threads, 0);

    std::vector<std::exception_ptr> failures(threads);

    std::atomic<bool> stopRequested{false};

    const auto affinity = GomokuParallel::requestedAffinity(threads);

    auto requestStop = [&]() noexcept { stopRequested.store(true, std::memory_order_relaxed); };

    auto task = [&](unsigned id) noexcept {
        try {
            WorkerScope scope(id, &stopRequested);

            GomokuParallel::ScopedSharedTT sharedScope(shared.get());

            GomokuParallel::WorkerAffinity pin(affinity.empty() ? -1 : affinity[id]);

            Game localGame = game;

            Search worker(reference.depth_, reference.profile_, reference.useTT_, false, 0);

            if (reference.inspection_)
                worker.inspection_ = &traces[id];

            worker.behavior_ = reference.behavior_;

            SearchResult completed{};

            try {
                bool cooperativeStop = false;

                completed =
                    worker.bestMoveUntil(localGame, player, started, deadline, &cooperativeStop);

                result.workerCooperativeStops[id] = cooperativeStop ? 1 : 0;
            } catch (const LazyCancelled&) {
                if (!stopRequested.load(std::memory_order_relaxed))
                    throw std::logic_error("Unexpected Lazy cancellation");

                completed.move = {-1, -1};
                completed.reachedDepth = 0;
                completed.timedOut = false;

                result.workerCancelled[id] = 1;
            }

            if (!localGame.sameState(game))
                throw std::logic_error("Lazy worker modified root");

            if (completed.move.x >= 0) {
                Game legal = localGame;

                if (!legal.play(completed.move, player))
                    throw std::logic_error("Illegal Lazy SMP result");
            }

            pin.restore();
            result.workers[id] = completed;
        } catch (...) {
            failures[id] = std::current_exception();
            requestStop();
        }

        if (id == 0 && threads > 1)
            requestStop();
    };

    std::vector<std::thread> background;
    background.reserve(threads - 1);

    try {
        for (unsigned id = 1; id < threads; ++id)
            background.emplace_back(task, id);

        task(0);
    } catch (...) {
        requestStop();

        for (auto& thread : background)
            if (thread.joinable())
                thread.join();

        throw;
    }

    for (auto& thread : background)
        thread.join();

    for (const auto& failure : failures)
        if (failure)
            std::rethrow_exception(failure);

    if (result.workerCancelled.front() || result.workerCooperativeStops.front())
        throw std::logic_error("Lazy primary cancelled without worker error");

    result.selectedWorker = selectWorker(result);

    result.selected = result.workers[result.selectedWorker];

    result.selected.workStats = {};

    for (const auto& worker : result.workers)
        result.selected.workStats.merge(worker.totalWork());

    result.selected.hasWorkStats = true;

    if (reference.inspection_) {
        auto& snapshot = *reference.inspection_;

        snapshot = std::move(traces[result.selectedWorker]);

        snapshot.selectedWorker = static_cast<int>(result.selectedWorker);

        snapshot.workers.reserve(threads);

        for (unsigned id = 0; id < threads; ++id) {
            const auto& worker = result.workers[id];

            snapshot.workers.push_back({id, worker.move, worker.reachedDepth, worker.score,
                                        worker.totalWork().nodes, worker.milliseconds,
                                        result.workerCancelled[id] != 0,
                                        result.workerCooperativeStops[id] != 0, worker.timedOut});
        }

        if (shared) {
            snapshot.snapshotTT(game, player, result.selected,
                                [&](std::uint64_t key) { return shared->probe(key); });
        }
    }

    result.selected.timedOut = result.workers.front().timedOut || result.selected.timedOut ||
                               result.workerCooperativeStops[result.selectedWorker];

    if (result.selected.move.x >= 0) {
        Game legal = game;

        if (!legal.play(result.selected.move, player))
            throw std::logic_error("Illegal selected Lazy move");
    }

    result.milliseconds = std::chrono::duration<double, std::milli>(Clock::now() - started).count();

    result.selected.milliseconds = result.milliseconds;

    return result;
}
