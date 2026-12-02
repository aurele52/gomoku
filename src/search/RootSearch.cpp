#include "search/Search.hpp"
#include "diagnostics/Reports.hpp"
#include "evaluation/Evaluation.hpp"
#include "game/Game.hpp"
#include "search/SearchResult.hpp"
#include "diagnostics/Profiling.hpp"
#include <cstdint>
#include <ratio>
#include "game/ScopedMove.hpp"
#include "tactics/ThreatProof.hpp"
#include "tactics/ThreatSearch.hpp"
#include "memory/Zobrist.hpp"

#include "search/SearchInternal.hpp"
#include "search/MoveOrdering.hpp"

#ifdef GOMOKU_ENABLE_PARALLEL
#include "parallel/Parallel.hpp"
#endif

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

using namespace GomokuSearch;

SearchResult Search::bestMove(const Game& game, int player) {
    // Pendant une iteration, utiliser la recherche
    // normale pour eviter un appel recursif infini.
    if (!iterating_ && defaultBudgetMs_ > 0)
        return bestMoveTimed(game, player, defaultBudgetMs_);

    auto start = std::chrono::steady_clock::now();

    SearchResult result;

    if (inspection_) {
        if (!iterating_)
            *inspection_ = SearchTrace{};

        inspection_->begin();
    }

    // Runs on normal return and on deadline unwinding.
    struct AccountIteration {
        SearchStats* total;
        const SearchStats& current;

        ~AccountIteration() noexcept {
            if (total)
                total->merge(current);
        }
    } accountIteration{activeWorkStats_, result.stats};

    [[maybe_unused]] GomokuDiagnostics::RootReportScope lmrTrace{result.stats};

    // Pendant l'iterative deepening, conserver
    // les informations des profondeurs precedentes.
    if (!iterating_) {

        killers_ = {};
        history_ = {};

        if (useTT_)
            table_.clear();
    }

    if (useTT_)
        table_.beginDepth(depth_);

    SearchTiming* previousActiveTiming = activeTiming_;

    activeTiming_ = profile_ ? &result.timing : nullptr;

    GameTiming* previousGameTiming =
        Game::setTiming(activeTiming_ ? &activeTiming_->rules : nullptr);

    // Restore both profiling pointers even on exceptions.
    struct RestoreTiming {
        SearchTiming*& active;
        SearchTiming* previousActive;
        GameTiming* previousGame;

        ~RestoreTiming() noexcept {
            active = previousActive;
            Game::setTiming(previousGame);
        }
    } restoreTiming{activeTiming_, previousActiveTiming, previousGameTiming};

    int alpha = -INF;
    int beta = INF;

    checkDeadline();
    const std::uint64_t rootHash = useTT_ ? Zobrist::hash(game, player) : 0;

    auto rootMoves = candidates(game, player);
    checkDeadline();

    // analyse tactique exacte a la racine.
    // Les simulations passent par Game::play pour respecter
    // les captures, le double-trois et les cinq cassables.
    // etat mutable partage entre
    // les simulations tactiques et la recherche racine.
    Game workingGame = game;

    const int opponent = 3 - player;

    auto canWinImmediately = [&](Game& position, int side) {
        auto options = candidates(position, side);

        for (Move option : options) {
            checkDeadline();

            ++result.stats.tacticalProbes;

            ScopedMove applied(position, option, side);

            if (applied && position.winner == side)
                return true;
        }

        return false;
    };

    std::vector<Move> wins;
    std::vector<Move> defenses;
    std::vector<Move> ordinary;
    std::vector<Move> forkCandidates;

    bool opponentThreat = false;

    if (game.winner == 0 && (player == 1 || player == 2)) {
        opponentThreat = canWinImmediately(workingGame, opponent);

        result.stats.rootOpponentThreats = opponentThreat ? 1 : 0;

        for (Move move : rootMoves) {
            checkDeadline();

            ++result.stats.tacticalProbes;

            ScopedMove applied(workingGame, move, player);

            Game& next = workingGame;

            if (!applied) {
                ordinary.push_back(move);
                continue;
            }

            if (next.winner == player) {
                wins.push_back(move);
                continue;
            }

            // selection geometrique rapide.
            // La preuve complete intervient plus loin.
            if (depth_ <= 2 && next.winner == 0 &&
                ThreatSearch::hasTwoPotentialFiveFinishes(next, move, player))
                forkCandidates.push_back(move);

            bool safe = next.winner == 3;

            if (opponentThreat && next.winner == 0)
                safe = !canWinImmediately(next, opponent);

            if (opponentThreat && safe)
                defenses.push_back(move);
            else
                ordinary.push_back(move);
        }

        result.stats.rootImmediateWins = wins.size();
        result.stats.rootSafeDefenses = defenses.size();

        rootMoves.clear();
        rootMoves.insert(rootMoves.end(), wins.begin(), wins.end());
        rootMoves.insert(rootMoves.end(), defenses.begin(), defenses.end());
        rootMoves.insert(rootMoves.end(), ordinary.begin(), ordinary.end());
    }

    if (verifyHashEnabled() && !workingGame.sameState(game))
        throw std::logic_error("tactical restoration mismatch");

    // Une victoire immediate est optimale.
    // Si l'adversaire menace de gagner et qu'une
    // defense sure existe, les autres coups perdent
    // immediatement : on peut les exclure de la recherche.
    std::size_t searchCount = rootMoves.size();

    if (!wins.empty())
        searchCount = 1;
    else if (opponentThreat && !defenses.empty())
        searchCount = defenses.size();

    // essayer le meilleur coup de la
    // profondeur precedente en premier.
    //
    // Ne pas sortir de l'ensemble des coups autorises
    // par l'analyse tactique.
    if (iterating_ && previousIterationBest_.x >= 0 && searchCount > 1) {

        auto searchableEnd = rootMoves.begin() + searchCount;

        auto pv = std::find_if(rootMoves.begin(), searchableEnd, [&](Move move) {
            return move.x == previousIterationBest_.x && move.y == previousIterationBest_.y;
        });

        if (pv != searchableEnd && pv != rootMoves.begin()) {
            std::rotate(rootMoves.begin(), pv, pv + 1);

            ++result.stats.rootPvPromotions;
        }
    }

    result.stats.rootMoves = rootMoves.size();

    if (inspection_)
        inspection_->plan(rootMoves, searchCount);
    // preuve tactique a faible profondeur.
    // P3 peut deja voir cette sequence de trois demi-coups.
    // On limite le surcout a 20 ms et 1800 simulations
    // pour l'ensemble des candidats.
    if (depth_ <= 2 && wins.empty() && !forkCandidates.empty()) {

        using Clock = std::chrono::steady_clock;

        auto proofDeadline = Clock::now() + std::chrono::milliseconds(20);

        if (deadlineActive_ && deadline_ < proofDeadline)
            proofDeadline = deadline_;

        for (Move fork : forkCandidates) {
            checkDeadline();

            if (Clock::now() >= proofDeadline)
                break;

            auto proof = ThreatSearch::verifyTwoTurnWin(game, player, fork, 1800, proofDeadline);

            result.stats.rootThreatProbes += proof.probes;

            if (!proof.forced)
                continue;

            checkDeadline();

            // Victoire au deuxieme coup du joueur :
            // trois demi-coups depuis la racine.
            // Inferieure en priorite a une victoire
            // immediate, quelle que soit la profondeur.
            result.move = fork;
            result.score = WIN_SCORE + depth_ - 3;
            result.reachedDepth = depth_;
            ++result.stats.rootForcedWins;

            if (inspection_) {
                inspection_->pendingProof = fork;
                inspection_->pendingForkProof = true;
            }

            result.milliseconds =
                std::chrono::duration<double, std::milli>(Clock::now() - start).count();

            if (inspection_) {
                inspection_->complete(result);

                if (!iterating_)
                    finishInspection(game, player, result);
            }

            return result;
        }
    }

#ifdef GOMOKU_ENABLE_PARALLEL
    // Diversification des assistants.
    // Ne jamais modifier une victoire immediate
    // ou une position exigeant une defense.
    if (depth_ >= 3 && wins.empty() && !opponentThreat && game.captures[1] < 8 &&
        game.captures[2] < 8 && ParallelSearch::lazyRootOrderingEnabled()) {
        std::vector<int> priorities;
        priorities.reserve(rootMoves.size());

        for (Move move : rootMoves) {
            checkDeadline();

            priorities.push_back(tacticalPriority(game, move, player));
        }

        ParallelSearch::diversifyRoot(rootMoves, priorities, searchCount);
    }
#endif

    // Bounded tactical proof search.
    //
    //
    // Proofs are currently ordering hints only.
    // Never manufacture an exact Negamax score.

    if (depth_ >= 5 && wins.empty() && searchCount > 0 && !profile_ && game.winner == 0 &&
        (player == 1 || player == 2)
#ifdef GOMOKU_ENABLE_PARALLEL
        && (!ParallelSearch::inLazyWorker() || ParallelSearch::primaryLazyWorker())
#endif
    ) {
        ThreatProof::Limits limits;

        limits.plies = std::min(11, depth_ % 2 ? depth_ : depth_ - 1);

        limits.maxProbes = 300000;

#ifdef GOMOKU_ENABLE_PARALLEL
        limits.cancelled = &ParallelSearch::lazyCancellationRequested;
#endif

        limits.deadline = ThreatProof::Clock::now() + std::chrono::milliseconds(12);

        if (deadlineActive_)
            limits.deadline = std::min(limits.deadline, deadline_);

        const std::vector<Move> searchable(rootMoves.begin(), rootMoves.begin() + searchCount);

        const auto proof = ThreatProof::solve(game, player, searchable, limits);

        result.stats.rootThreatProbes += proof.probes;

        checkDeadline();

        if (proof.proven()) {
            if (inspection_)
                inspection_->pendingProof = proof.move;
            auto end = rootMoves.begin() + searchCount;

            auto first = std::find_if(rootMoves.begin(), end, [&](Move move) {
                return move.x == proof.move.x && move.y == proof.move.y;
            });

            if (first != end)
                std::rotate(rootMoves.begin(), first, first + 1);
        }
    }

    if (inspection_)
        inspection_->plan(rootMoves, searchCount);

    ++result.stats.expanded;
    result.stats.generated += rootMoves.size();
    result.stats.maxBranch = rootMoves.size();

    std::optional<Evaluation::Incremental> rootCache;

    if (useIncremental_)
        rootCache.emplace(game);

    bool rootFoundLegal = false;
    bool distantChecked = false;

    // PVS a la racine.

    for (std::size_t i = 0; i < searchCount || (!rootFoundLegal && !distantChecked); ++i) {

        checkDeadline();

        if (i == searchCount) {
            distantChecked = true;

            std::size_t previous = rootMoves.size();
            appendDistantEmpties(game, rootMoves);
            searchCount = rootMoves.size();

            if (inspection_)
                inspection_->plan(rootMoves, searchCount, true);

            result.stats.generated += searchCount - previous;
            result.stats.rootMoves = searchCount;

            result.stats.maxBranch =
                std::max(result.stats.maxBranch, static_cast<std::uint64_t>(searchCount));

            if (i >= searchCount)
                break;
        }

        Move move = rootMoves[i];

        if (inspection_)
            inspection_->pending[i].attempted = true;

        // restauration automatique entre
        // les candidats, y compris en cas de deadline.
        auto applied = [&]() {
            SearchTimer timer(activeTiming_ ? &activeTiming_->plays : nullptr);

            return ScopedMove(workingGame, move, player);
        }();

        if (!applied)
            continue;

        const MoveChanges& changes = applied.changes();
        const UndoState& previous = applied.state();

        Game& next = workingGame;

        const std::uint64_t childHash = useTT_ ? Zobrist::nextHash(rootHash, next, previous) : 0;

        if (useTT_ && verifyHashEnabled() && childHash != Zobrist::hash(next, 3 - player))
            throw std::logic_error("root child hash mismatch");

        rootFoundLegal = true;

        if (inspection_) {
            auto& sample = inspection_->pending[i];

            sample.legal = true;
            sample.childHash = useTT_ ? childHash : Zobrist::hash(next, 3 - player);

            sample.alpha = alpha;
            sample.beta = beta;
            sample.branch = result.stats;
        }

        Evaluation::ScopedEvaluation childCache(
            rootCache ? &*rootCache : nullptr, activeTiming_ ? &activeTiming_->cacheUndo : nullptr);

        // Le premier coup legal est recherche avec
        // la fenetre complete.
        //
        // Pour les suivants, on commence par une
        // fenetre nulle afin de tester si le coup
        // peut ameliorer alpha.
        //
        // result.move.x >= 0 garantit qu'un premier
        // coup legal a deja ete evalue.
        const bool rootScout = result.move.x >= 0 && alpha + 1 < beta;

        int score;

        if (inspection_)
            inspection_->pending[i].scout = rootScout;

        if (rootScout) {
            ++result.stats.pvsScouts;

            score = -negamax(next, 3 - player, depth_ - 1, -alpha - 1, -alpha, result.stats, 1,
                             rootCache ? &*rootCache : nullptr, childHash, &childCache, &changes);

            if (score > alpha) {
                // A la racine, on veut le score
                // du meilleur coup et non une
                // simple borne issue du scout.
                //
                // On relance donc aussi si le
                // scout depasse beta.
                ++result.stats.pvsResearches;

                if (inspection_)
                    inspection_->pending[i].researched = true;

                score =
                    -negamax(next, 3 - player, depth_ - 1, -beta, -alpha, result.stats, 1,
                             rootCache ? &*rootCache : nullptr, childHash, &childCache, &changes);
            }
        } else {
            score = -negamax(next, 3 - player, depth_ - 1, -beta, -alpha, result.stats, 1,
                             rootCache ? &*rootCache : nullptr, childHash, &childCache, &changes);
        }

        if (inspection_) {
            auto& sample = inspection_->pending[i];

            sample.evaluated = true;
            sample.score = score;
            sample.finishBranch(result.stats);
        }

        if (result.move.x < 0 || score > result.score) {
            result.move = move;
            result.score = score;
        }

        alpha = std::max(alpha, score);
    }

    if (verifyHashEnabled() && !workingGame.sameState(game))
        throw std::logic_error("root restoration mismatch");

    auto end = std::chrono::steady_clock::now();

    result.milliseconds = std::chrono::duration<double, std::milli>(end - start).count();

    result.reachedDepth = depth_;

    if (inspection_) {
        inspection_->complete(result);

        if (!iterating_)
            finishInspection(game, player, result);
    }

    return result;
}
