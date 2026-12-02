#include "search/Search.hpp"
#include "evaluation/Evaluation.hpp"
#include "game/Game.hpp"
#include "memory/Transposition.hpp"
#include "diagnostics/SearchStats.hpp"
#include <chrono>
#include <cstddef>
#include <cstdint>
#include "game/ScopedMove.hpp"
#include "memory/Zobrist.hpp"

#include "search/SearchInternal.hpp"
#include "search/MoveOrdering.hpp"
#include "search/LMR.hpp"

#ifdef GOMOKU_ENABLE_PARALLEL
#include "parallel/Parallel.hpp"
#endif

#include <algorithm>
#include <memory>
#include <optional>
#include <stdexcept>
#include <vector>

using namespace GomokuSearch;

int Search::evaluate(const Game& game, int player) const {
    SearchTimer timer(activeTiming_ ? &activeTiming_->heuristic : nullptr);

    return Evaluation::score(game, player, behavior_);
}

void Search::checkDeadline() const {
#ifdef GOMOKU_ENABLE_PARALLEL
    if (ParallelSearch::lazyCancellationRequested())
        throw ParallelSearch::LazyCancelled{};
#endif

    if (deadlineActive_ && std::chrono::steady_clock::now() >= deadline_)
        throw DeadlineReached{};
}

int Search::negamax(Game& game, int player, int depth, int alpha, int beta, SearchStats& stats,
                    int ply, Evaluation::Incremental* cache, std::uint64_t incrementalHash,
                    Evaluation::ScopedEvaluation* pendingCache,
                    const MoveChanges* parentChanges) const {
    checkDeadline();

    // materialiser le cache enfant seulement
    // apres les retours anticipes de Negamax.
    //
    // Le parent conserve le stockage pour reutiliser
    // le meme cache lors des recherches PVS et LMR.
    const auto materializeCache = [&]() {
        if (!cache || !pendingCache)
            return;

        // modifier le cache unique
        // uniquement si cette transition en a besoin.
        if (!pendingCache->materialized()) {
            SearchTimer timer(activeTiming_ ? &activeTiming_->cacheUpdates : nullptr);

            pendingCache->materialize(game, *parentChanges, 3 - player);
        }

        // Verification exacte des champs du cache,
        // uniquement dans le mode differentiel.
        if (checkIncremental_ && !cache->sameState(Evaluation::Incremental(game)))
            throw std::logic_error("reversible cache state mismatch");
    };

    ++stats.nodes;
    stats.maxDepth = std::max(stats.maxDepth, ply);

    if (game.winner != 0) {
        if (game.winner == 3)
            return 0;

        if (game.winner == player)
            return WIN_SCORE + depth;

        return -WIN_SCORE - depth;
    }

    if (depth == 0) {
        materializeCache();

        ++stats.evaluations;

        if (cache) {
            SearchTimer timer(activeTiming_ ? &activeTiming_->heuristic : nullptr);

            const int value = cache->score(game, player, behavior_);

            if (checkIncremental_ && value != Evaluation::score(game, player, behavior_))
                throw std::logic_error("divergence evaluation incrementale");

            return value;
        }

        return evaluate(game, player);
    }

    std::uint64_t key = 0;
    Move cachedMove{};

    if (useTT_) {
        key = incrementalHash;

        if (verifyHashEnabled() && key != Zobrist::hash(game, player))
            throw std::logic_error("Incremental node hash mismatch");
        ++stats.ttProbes;

#ifdef GOMOKU_ENABLE_PARALLEL
        std::optional<TranspositionTable::Entry> snapshot;

        const TranspositionTable::Entry* entry = nullptr;

        if (auto* shared = ParallelSearch::activeSharedTT()) {
            snapshot = shared->probe(key);

            if (snapshot)
                entry = &*snapshot;
        } else {
            entry = table_.find(key);
        }
#else
        const auto* entry = table_.find(key);
#endif

        if (entry) {
            ++stats.ttHits;
            cachedMove = entry->bestMove;

            // Les scores de victoire dependent de depth.
            // Ne reutiliser que les profondeurs exactes.
            if (entry->depth == depth) {
                if (entry->bound == TranspositionTable::Bound::Exact) {
                    ++stats.ttCutoffs;
                    return entry->score;
                }

                if (entry->bound == TranspositionTable::Bound::Lower)
                    alpha = std::max(alpha, entry->score);

                if (entry->bound == TranspositionTable::Bound::Upper)
                    beta = std::min(beta, entry->score);

                if (alpha >= beta) {
                    ++stats.ttCutoffs;
                    return entry->score;
                }
            }
        }
    }

    const int alphaStart = alpha;
    const int betaStart = beta;

    int best = -INF;
    Move bestMove{};
    bool foundLegal = false;
    int legalMovesSearched = 0;
    bool hasUnverifiedLMR = false;
    int verifiedBest = -INF;
    Move verifiedMove{};
    bool verifiedRaise = false;
    bool threatChecked = false;
    bool criticalPosition = false;

    materializeCache();

    // Keep parent buffers alive during recursion.
    // Out-of-range plies use independent local storage.
    std::vector<Move> localMoves;

    auto& moves = ply >= 0 && ply < CANDIDATE_BUFFER_PLIES ? candidateBuffers_[ply] : localMoves;

    generateCandidates(game, player, ply, moves);

    // A missing TT move cannot match a candidate.
    if (game.inside(cachedMove.x, cachedMove.y)) {
        const auto cached = std::find_if(moves.begin(), moves.end(), [&](Move move) {
            return move.x == cachedMove.x && move.y == cachedMove.y;
        });

        if (cached != moves.end())
            std::rotate(moves.begin(), cached, cached + 1);
    }

#ifdef GOMOKU_ENABLE_PARALLEL
    // diversification interne des assistants.
    //
    // Conserver les premiers candidats, TT Move,
    // killers et toutes les fortes priorites.
    // Ne pas modifier les positions critiques.
    if (ParallelSearch::lazyInternalOrderingEnabled(ply, depth) && moves.size() >= 5 &&
        game.captures[1] < 8 && game.captures[2] < 8 && !lmrCriticalLine(game)) {
        const std::size_t end =
            std::min(moves.size(), ParallelSearch::lazyInternalOrderingWindow());

        // Toutes les positions hors fenetre
        // sont protegees par construction.
        std::vector<int> priorities(moves.size(), 2500);

        for (std::size_t i = 3; i < end; ++i) {
            checkDeadline();

            const Move move = moves[i];

            bool protectedMove = move.x == cachedMove.x && move.y == cachedMove.y;

            if (ply >= 0 && ply < MAX_KILLER_PLY) {
                const auto& killers = killers_[ply];

                for (Move killer : killers) {
                    protectedMove = protectedMove || (move.x == killer.x && move.y == killer.y);
                }
            }

            if (!protectedMove)
                priorities[i] = tacticalPriority(game, move, player);
        }

        ParallelSearch::diversifyInternal(moves, priorities);
    }
#endif

    ++stats.expanded;
    stats.generated += moves.size();
    stats.maxBranch = std::max(stats.maxBranch, static_cast<std::uint64_t>(moves.size()));

    // ScopedMove restores the same parent between
    // siblings, so this value is constant at this node.
    const bool parentCaptureRisk = game.captures[1] >= 8 || game.captures[2] >= 8;

    std::size_t candidateIndex = 0;
    bool distantChecked = false;

    while (candidateIndex < moves.size() || (!foundLegal && !distantChecked)) {

        checkDeadline();

        if (candidateIndex == moves.size()) {
            distantChecked = true;

            std::size_t previous = moves.size();
            appendDistantEmpties(game, moves);

            stats.generated += moves.size() - previous;
            stats.maxBranch = std::max(stats.maxBranch, static_cast<std::uint64_t>(moves.size()));

            if (candidateIndex == moves.size())
                break;
        }

        Move move = moves[candidateIndex++];

        // informations du parent requises par
        // LMR. Elles doivent etre obtenues avant Apply.
        const bool lmrEligible = depth >= 3 && legalMovesSearched >= 3;

        bool ttMove = move.x == cachedMove.x && move.y == cachedMove.y;

        bool killerMove = false;
        if (ply >= 0 && ply < MAX_KILLER_PLY) {
            const auto& km = killers_[ply];
            killerMove = (km[0].x == move.x && km[0].y == move.y) ||
                         (km[1].x == move.x && km[1].y == move.y);
        }

        // le calcul de la position
        // critique peut attendre un candidat qui
        // n'est pas deja protege.
        //
        // Le resultat reste memorise pour tous
        // les candidats du meme noeud.
        if (lmrEligible && !ttMove && !killerMove && !parentCaptureRisk && !threatChecked) {
            criticalPosition = lmrCriticalLine(game);
            threatChecked = true;
        }

        // Conserver le short-circuit de la protection
        // historique pour limiter les calculs inutiles.
        const bool parentTactical = lmrEligible && !ttMove && !killerMove && !criticalPosition &&
                                    !parentCaptureRisk &&
                                    tacticalPriority(game, move, player) >= 2500;

        // Le plateau parent complet n'est conserve que
        // dans le mode de verification differentielle.
        std::unique_ptr<Game> referenceParent;

        if (lmrEligible && verifyLmrEnabled())
            referenceParent = std::make_unique<Game>(game);

        // aucun Game enfant n'est copie.
        // Le destructeur restaure le parent sur tous
        // les chemins de sortie, exceptions comprises.
        auto applied = [&]() {
            SearchTimer timer(activeTiming_ ? &activeTiming_->plays : nullptr);

            return ScopedMove(game, move, player);
        }();

        if (!applied)
            continue;

        const MoveChanges& changes = applied.changes();
        const UndoState& previous = applied.state();

        // Alias de l'etat enfant pendant la transition.
        Game& next = game;

        foundLegal = true;
        ++legalMovesSearched;

        // Une victoire immediate est optimale.
        // Le resultat est exact pour cette profondeur.
        if (next.winner == player) {
            int score = WIN_SCORE + depth - 1;

            if (useTT_ && storeTT(key, depth, score, TranspositionTable::Bound::Exact, move))
                ++stats.ttStores;

            return score;
        }

        const std::uint64_t childHash =
            useTT_ ? Zobrist::nextHash(incrementalHash, next, previous) : 0;

        if (useTT_ && verifyHashEnabled() && childHash != Zobrist::hash(next, 3 - player))
            throw std::logic_error("child hash mismatch");

        // LMR sur les coups tardifs non tactiques.
        int reduction = 0;

        if (lmrEligible) {
            ++stats.lmrConsidered;

            bool protectedMove =
                ttMove || killerMove || criticalPosition || next.winner != 0 || parentCaptureRisk ||
                next.captures[player] != previous.captures[player] || parentTactical;

            if (verifyLmrEnabled()) {
                const Game& parent = *referenceParent;

                const bool referenceProtected = ttMove || killerMove || lmrCriticalLine(parent) ||
                                                next.winner != 0 || parent.captures[1] >= 8 ||
                                                parent.captures[2] >= 8 ||
                                                next.captures[player] != parent.captures[player] ||
                                                tacticalPriority(parent, move, player) >= 2500;

                if (referenceProtected != protectedMove)
                    throw std::logic_error("LMR protection mismatch");
            }

            if (!protectedMove) {
                protectedMove = lmrForcingMoveAfter(next, move, player);

                if (verifyLmrEnabled()) {
                    if (changes.count != 1 || next.cell(move.x, move.y) != player)
                        throw std::logic_error("LMR requires a legal non-capture move");

                    const bool reference =
                        referenceLmrForcingMove(*referenceParent, next, move, player);

                    if (reference != protectedMove)
                        throw std::logic_error("LMR classification mismatch");
                }
            }

            if (protectedMove) {
                ++stats.lmrProtected;
            } else {
                reduction = (depth >= 7 && legalMovesSearched >= 10) ? 2 : 1;
            }
        }

        // PVS / NegaScout.
        // Une fenetre nulle suffit souvent pour les
        // coups qui suivent le premier coup legal.
        //
        // Si la fenetre est deja nulle, une nouvelle
        // recherche scout n'apporterait aucun benefice.
        const bool pvsScout = legalMovesSearched > 1 && alpha + 1 < beta;

        Evaluation::ScopedEvaluation childCache(cache, activeTiming_ ? &activeTiming_->cacheUndo
                                                                     : nullptr);

        int score;
        bool fullySearched = true;

        if (reduction > 0) {
            ++stats.lmrReductions;
            stats.lmrReducedPlies += reduction;

            // Premiere etape : recherche LMR reduite.
            score = -negamax(next, 3 - player, depth - 1 - reduction, -alpha - 1, -alpha, stats,
                             ply + 1, cache, childHash, &childCache, &changes);

            if (score > alpha) {
                // Le LMR ne suffit plus : revenir a la
                // profondeur nominale du coup.
                ++stats.lmrResearches;

                if (pvsScout) {
                    // Deuxieme etape : PVS a profondeur
                    // complete avec fenetre nulle.
                    ++stats.pvsScouts;

                    score = -negamax(next, 3 - player, depth - 1, -alpha - 1, -alpha, stats,
                                     ply + 1, cache, childHash, &childCache, &changes);

                    if (score > alpha && score < beta) {
                        // Troisieme etape : le scout
                        // annonce une amelioration.
                        // Recuperer le score avec
                        // la fenetre complete.
                        ++stats.pvsResearches;

                        score = -negamax(next, 3 - player, depth - 1, -beta, -alpha, stats, ply + 1,
                                         cache, childHash, &childCache, &changes);
                    }
                } else {
                    // Recherche complete classique.
                    score = -negamax(next, 3 - player, depth - 1, -beta, -alpha, stats, ply + 1,
                                     cache, childHash, &childCache, &changes);
                }
            } else {
                // Un fail-low reduit ne constitue
                // pas une evaluation exacte.
                ++stats.lmrFailLows;
                hasUnverifiedLMR = true;
                fullySearched = false;
            }
        } else if (pvsScout) {
            // PVS sans reduction de profondeur.
            ++stats.pvsScouts;

            score = -negamax(next, 3 - player, depth - 1, -alpha - 1, -alpha, stats, ply + 1, cache,
                             childHash, &childCache, &changes);

            if (score > alpha && score < beta) {
                ++stats.pvsResearches;

                score = -negamax(next, 3 - player, depth - 1, -beta, -alpha, stats, ply + 1, cache,
                                 childHash, &childCache, &changes);
            }
        } else {
            // Premier coup ou PVS desactive :
            // Negamax alpha-beta habituel.
            score = -negamax(next, 3 - player, depth - 1, -beta, -alpha, stats, ply + 1, cache,
                             childHash, &childCache, &changes);
        }

        // Un fail-low reduit n'est pas un score exact.
        // Il ne peut pas etablir le meilleur score du noeud.
        if (fullySearched) {
            if (score > alpha)
                verifiedRaise = true;

            if (score > verifiedBest) {
                verifiedBest = score;
                verifiedMove = move;
            }

            if (score > best) {
                best = score;
                bestMove = move;
            }

            alpha = std::max(alpha, score);
        }

        if (alpha >= beta) {
            ++stats.cutoffs;

            // Killer Moves : garder deux coups par niveau.
            // History : recompenser les coupures frequentes.
            if (ply >= 0 && ply < MAX_KILLER_PLY) {
                auto& killers = killers_[ply];

                if (killers[0].x != move.x || killers[0].y != move.y) {
                    killers[1] = killers[0];
                    killers[0] = move;
                }

                int& history = history_[player][move.y * Game::SIZE + move.x];

                history = std::min(10000, history + depth * depth * 8);
            }

            break;
        }
    }

    // Eviter de transformer -INF en fausse victoire
    // pour le parent lorsqu'aucun candidat n'est legal.
    if (!foundLegal) {
        // Aucun coup legal sur l'ensemble du plateau.
        // Ne jamais renvoyer -INF : cela simulerait
        // une victoire inexistante pour le parent.
        return 0;
    }

    if (useTT_) {
        if (hasUnverifiedLMR) {
            // Ne pas annoncer un score exact lorsqu'une
            // branche n'a ete examinee qu'en profondeur reduite.
            // Une borne inferieure prouvee reste utilisable.
            if (verifiedRaise &&
                storeTT(key, depth, verifiedBest, TranspositionTable::Bound::Lower, verifiedMove))
                ++stats.ttStores;
        } else {
            auto bound = TranspositionTable::Bound::Exact;

            if (best <= alphaStart)
                bound = TranspositionTable::Bound::Upper;
            else if (best >= betaStart)
                bound = TranspositionTable::Bound::Lower;

            if (storeTT(key, depth, best, bound, bestMove))
                ++stats.ttStores;
        }
    }

    return best;
}

bool Search::storeTT(std::uint64_t key, int depth, int score, TranspositionTable::Bound bound,
                     Move bestMove) const {
#ifdef GOMOKU_ENABLE_PARALLEL
    if (auto* shared = ParallelSearch::activeSharedTT()) {
        return shared->store(key, depth, score, bound, bestMove);
    }
#endif

    return table_.store(key, depth, score, bound, bestMove);
}
