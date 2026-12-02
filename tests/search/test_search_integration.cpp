#include "search/Search.hpp"
#include "parallel/Parallel.hpp"
#include <stdexcept>
#include <iostream>

#include "game/Game.hpp"
#include "search/Search.hpp"
#include "parallel/Parallel.hpp"
#include "tactics/ThreatProof.hpp"
#include "memory/Transposition.hpp"

#include <cassert>
#include <iostream>

static void privateTT() {
    using Bound = TranspositionTable::Bound;

    TranspositionTable tt;

    assert(sizeof(TranspositionTable::Entry) == 16);
    assert(tt.bytes() == 1024 * 1024);
    assert(tt.ways() == 2);

    const auto stride = tt.bucketCount();

    assert(tt.store(0, 8, 100, Bound::Exact, {9, 9}));

    assert(tt.store(stride, 4, 50, Bound::Lower, {8, 9}));

    assert(tt.find(0));
    assert(tt.find(stride));

    assert(!tt.store(2 * stride, 3, 20, Bound::Upper, {7, 9}));

    assert(tt.store(2 * stride, 5, 80, Bound::Exact, {7, 9}));

    assert(tt.find(0));
    assert(!tt.find(stride));
    assert(tt.find(2 * stride));

    assert(!tt.store(0, 7, 0, Bound::Exact, {9, 9}));

    assert(tt.find(0)->score == 100);

    assert(tt.store(0, 8, 120, Bound::Lower, {9, 8}));

    assert(tt.find(0)->score == 120);

    tt.clear();

    assert(!tt.find(0));

    tt.release();
    assert(!tt.allocated());

    tt.allocate();
    assert(tt.bytes() == 1024 * 1024);

    std::cout << "PRIVATE_TT_DEPTH=PASS\n";
}

static void vcf() {
    Game game;

    for (int x = 5; x < 9; ++x) {
        assert(game.play({x, 9}, 1));
        assert(game.play({x, 1}, 2));
    }

    const Game original = game;

    ThreatProof::Limits limits;
    limits.plies = 3;

    const auto result = ThreatProof::verify(game, 1, {9, 9}, limits);

    assert(result.proven());
    assert(game.sameState(original));

    std::cout << "VCF_IMMEDIATE_WIN=PASS\n";

    Game emptyBoard;

    const auto notProven = ThreatProof::verify(emptyBoard, 1, {9, 9}, limits);

    assert(!notProven.proven());

    std::cout << "VCF_NEGATIVE_POSITION=PASS\n";
}

static void vcfForced() {
    Game game;

    // Black can create an open four.
    for (int x = 6; x <= 8; ++x) {
        assert(game.play({x, 9}, 1));
        assert(game.play({x, 1}, 2));
    }

    const Game original = game;

    ThreatProof::Limits limits;
    limits.plies = 3;

    const auto forced = ThreatProof::verify(game, 1, {9, 9}, limits);

    assert(forced.proven());
    assert(game.sameState(original));
    assert(forced.defenseNodes > 0);
    assert(forced.legalReplies > 0);

    std::cout << "VCF_FORCED_THREE_PLIES=PASS\n";

    // One ply cannot prove a non-immediate win.
    limits.plies = 1;

    const auto shortProof = ThreatProof::verify(game, 1, {9, 9}, limits);

    assert(!shortProof.proven());

    std::cout << "VCF_DEPTH_LIMIT=PASS\n";

    // No available probes.
    limits.plies = 3;
    limits.maxProbes = 0;

    const auto exhausted = ThreatProof::verify(game, 1, {9, 9}, limits);

    assert(!exhausted.proven());

    assert(exhausted.status == ThreatProof::Status::Exhausted);

    assert(exhausted.probes == 0);

    // Deadline already expired.
    limits.maxProbes = 300000;
    limits.deadline = ThreatProof::Clock::now();

    const auto expired = ThreatProof::verify(game, 1, {9, 9}, limits);

    assert(!expired.proven());

    assert(expired.status == ThreatProof::Status::Exhausted);

    assert(game.sameState(original));

    std::cout << "VCF_BUDGET_LIMITS=PASS\n";
}

static void lazy() {

    Game game;

    assert(game.play({9, 9}, 1));
    assert(game.play({10, 9}, 2));
    assert(game.play({9, 10}, 1));
    assert(game.play({8, 9}, 2));

    const Game original = game;

    Search::setDefaultBudgetMs(0);

    for (unsigned threads : {1u, 2u, 4u}) {
        for (int budget : {50, 100, 200}) {
            Search search(10);

            const auto result = ParallelSearch::lazyTimed(search, game, 1, threads, budget);

            assert(result.workers.size() == threads);
            assert(result.selectedWorker < threads);

            assert(!result.workerCancelled.front());
            assert(!result.workerCooperativeStops.front());

            assert(game.sameState(original));

            Game legal = game;

            assert(legal.play(result.selected.move, 1));

            std::cout << "LAZY_VALID"
                      << " threads=" << threads << " budget=" << budget
                      << " depth=" << result.selected.reachedDepth << " ms=" << result.milliseconds
                      << '\n';
        }
    }

    std::cout << "LAZY_SMP_INTEGRATION=PASS\n";
}

static void sharedTTDefault() {
    SharedTranspositionTable tt(2);

    assert(tt.bytes() == 2 * 1024 * 1024);
    assert(tt.capacity() == 131072);
    assert(tt.bucketCount() == 32768);
    assert(tt.storageAligned());

#if defined(__clang__) && defined(__x86_64__) && defined(__GCC_HAVE_SYNC_COMPARE_AND_SWAP_16)

    assert(tt.lockCount() == 0);
    assert(tt.lockBytes() == 0);

    std::cout << "SHARED_TT_DEFAULT_ATOMIC128=PASS\n";

#else

    assert(tt.lockCount() > 0);
    assert(tt.lockBytes() > 0);

    std::cout << "SHARED_TT_PORTABLE_MUTEX=PASS\n";

#endif
}

static void testDynamicSearch() {
    auto require = [](bool condition, const char* message) {
        if (!condition)
            throw std::runtime_error(message);
    };

    Game game;

    require(game.play({9, 9}, 1), "Invalid setup");
    require(game.play({0, 0}, 2), "Invalid setup");
    require(game.play({10, 9}, 1), "Invalid setup");
    require(game.play({2, 0}, 2), "Invalid setup");

    const Game original = game;

    Evaluation::BehaviorProfile active{};
    active.alignment[1] = 10;

    Search::setDefaultBudgetMs(0);

    Search reference(1);

    const auto neutral = reference.bestMove(game, 1);

    reference.setBehaviorProfile(active);

    const auto adapted = reference.bestMove(game, 1);

    require(neutral.stats.evaluations > 0, "Neutral search skipped evaluation");

    require(adapted.stats.evaluations > 0, "Dynamic search skipped evaluation");

    require(adapted.score > neutral.score, "Search does not use dynamic evaluation");

    std::cout << "DYNAMIC_SEARCH_ACTIVE=PASS"
              << " neutral=" << neutral.score << " adapted=" << adapted.score << '\n';

    for (unsigned threads : {1u, 4u}) {
        const auto parallel = ParallelSearch::lazyTimed(reference, game, 1, threads, 1000);

        require(parallel.selected.reachedDepth == 1, "Unexpected parallel depth");

        require(parallel.selected.score == adapted.score, "Parallel dynamic score mismatch");

        unsigned completed = 0;

        for (std::size_t i = 0; i < parallel.workers.size(); ++i) {
            const auto& worker = parallel.workers[i];

            if (parallel.workerCancelled[i] || worker.reachedDepth == 0)
                continue;

            require(worker.score == adapted.score, "Worker dynamic profile mismatch");

            ++completed;
        }

        require(completed > 0, "No completed worker");

        std::cout << "DYNAMIC_LAZY_T" << threads << "=PASS completed=" << completed
                  << " score=" << parallel.selected.score << '\n';
    }

    reference.setBehaviorProfile({});

    const auto restored = reference.bestMove(game, 1);

    require(restored.score == neutral.score, "Stale dynamic transposition score");

    require(restored.move.x == neutral.move.x && restored.move.y == neutral.move.y,
            "Neutral move was not restored");

    require(game.sameState(original), "Search modified the original board");

    std::cout << "DYNAMIC_PROFILE_RESET_TT=PASS\n";
    std::cout << "DYNAMIC_SEARCH_INTEGRATION=PASS\n";
}

int main() {
    testDynamicSearch();

    sharedTTDefault();

    privateTT();
    vcf();
    vcfForced();
    lazy();

    std::cout << "SEARCH_INTEGRATION_TEST=PASS\n";
}
