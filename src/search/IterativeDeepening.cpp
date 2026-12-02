#include "search/Search.hpp"
#include "game/Game.hpp"
#include "search/SearchResult.hpp"
#include <ratio>
#include "game/ScopedMove.hpp"

#ifdef GOMOKU_ENABLE_PARALLEL
#include "parallel/Parallel.hpp"
#endif

#include <algorithm>
#include <chrono>

SearchResult Search::bestMoveTimed(const Game& game, int player, int budgetMs) {

#ifdef GOMOKU_ENABLE_PARALLEL
    // Dispatch to Lazy SMP before sequential search.
    SearchResult lazyResult{};

    if (ParallelSearch::tryLazyTimed(*this, game, player, budgetMs, lazyResult))
        return lazyResult;

#endif

    using Clock = std::chrono::steady_clock;

    const auto started = Clock::now();

    return bestMoveUntil(game, player, started,
                         started + std::chrono::milliseconds(std::max(1, budgetMs)), nullptr);
}

SearchResult Search::bestMoveUntil(const Game& game, int player,
                                   std::chrono::steady_clock::time_point started,
                                   std::chrono::steady_clock::time_point deadline,
                                   bool* cooperativeCancellation) {
    using Clock = std::chrono::steady_clock;

    if (cooperativeCancellation)
        *cooperativeCancellation = false;

#ifndef GOMOKU_ENABLE_PARALLEL
    (void)cooperativeCancellation;
#endif

    const int targetDepth = depth_;

    if (inspection_)
        *inspection_ = SearchTrace{};

    SearchStats totalWork{};

    struct RestoreWorkStats {
        SearchStats*& slot;
        SearchStats* previous;

        ~RestoreWorkStats() noexcept {
            slot = previous;
        }
    } restoreWorkStats{activeWorkStats_, activeWorkStats_};

    activeWorkStats_ = &totalWork;

    SearchResult completed;
    bool hasCompleted = false;
    bool interrupted = false;

    // Coup de secours : disponible meme si P1
    // ne peut pas se terminer dans le budget.
    if (game.winner == 0 && (player == 1 || player == 2)) {

        Game fallbackGame = game;
        auto options = candidates(game, player);

        for (Move move : options) {
            ScopedMove applied(fallbackGame, move, player);

            if (applied) {
                completed.move = move;
                break;
            }
        }

        // Les candidats proches peuvent tous etre
        // illegaux : essayer alors le reste du plateau.
        if (completed.move.x < 0) {
            for (int y = 0; y < Game::SIZE; ++y) {
                for (int x = 0; x < Game::SIZE; ++x) {
                    if (game.cell(x, y) != 0)
                        continue;

                    ScopedMove applied(fallbackGame, {x, y}, player);

                    if (applied) {
                        completed.move = {x, y};
                        break;
                    }
                }

                if (completed.move.x >= 0)
                    break;
            }
        }
    }

    // La table et les historiques sont initialises
    // une seule fois pour toutes les profondeurs.
    killers_ = {};
    history_ = {};

    if (useTT_)
        table_.clear();

    previousIterationBest_ = {};
    iterating_ = true;
    deadlineActive_ = true;
    deadline_ = deadline;

    const auto resetSearchState = [&]() noexcept {
        depth_ = targetDepth;
        deadlineActive_ = false;
        iterating_ = false;
        activeTiming_ = nullptr;
    };

    try {
        for (int currentDepth = 1; currentDepth <= targetDepth; ++currentDepth) {

            checkDeadline();

#ifdef GOMOKU_ENABLE_PARALLEL
            if (!ParallelSearch::lazyIterationEnabled(currentDepth, targetDepth))
                continue;
#endif

            depth_ = currentDepth;

            // bestMove ne modifie completed qu'apres
            // avoir termine entierement une profondeur.
            SearchResult iteration = bestMove(game, player);

            if (iteration.move.x >= 0) {
                completed = iteration;
                hasCompleted = true;

                // Ne memoriser que les iterations
                // entierement terminees.
                previousIterationBest_ = iteration.move;
            }
        }
    } catch (const DeadlineReached&) {
        interrupted = true;
    }
#ifdef GOMOKU_ENABLE_PARALLEL
    catch (const ParallelSearch::LazyCancelled&) {
        if (!cooperativeCancellation) {
            resetSearchState();
            throw;
        }

        *cooperativeCancellation = true;
    }
#endif
    catch (...) {
        resetSearchState();
        throw;
    }

    resetSearchState();

    if (!hasCompleted)
        completed.reachedDepth = 0;

    completed.timedOut = interrupted;
    completed.workStats = totalWork;
    completed.hasWorkStats = true;

    completed.milliseconds =
        std::chrono::duration<double, std::milli>(Clock::now() - started).count();

    if (inspection_)
        finishInspection(game, player, completed);

    return completed;
}
