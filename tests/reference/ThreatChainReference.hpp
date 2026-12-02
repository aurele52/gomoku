#pragma once

#include "game/Game.hpp"
#include "reference/ThreatSearchModels.hpp"

#include <chrono>
#include <cstdint>

namespace ThreatChain {

using Clock = std::chrono::steady_clock;

struct Result {
    bool forced = false;
    bool exhausted = false;
    int winningPlies = 0;
    std::uint64_t probes = 0;
    std::uint64_t legalReplies = 0;
    std::uint64_t secondMoves = 0;
    std::uint64_t prefilterRejected = 0;
    std::uint64_t verifiedThreats = 0;
};

// Un resultat negatif signifie "non prouve".
// Seul forced=true constitue une preuve complete.

inline bool available(Result& result, std::uint64_t maxProbes, Clock::time_point deadline) {
    if (result.probes >= maxProbes || Clock::now() >= deadline) {
        result.exhausted = true;
        return false;
    }

    return true;
}

inline bool playChecked(const Game& game, Move move, int player, Game& next, Result& result,
                        std::uint64_t maxProbes, Clock::time_point deadline) {
    if (!available(result, maxProbes, deadline))
        return false;

    ++result.probes;
    next = game;

    return next.play(move, player);
}

// Filtre conservateur pour les coups d'attaque.
// Une preuve positive reste correcte, mais cette
// selection peut manquer certaines victoires.
inline bool nearAttacker(const Game& game, Move move, int player) {
    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            if (dx == 0 && dy == 0)
                continue;

            int x = move.x + dx;
            int y = move.y + dy;

            if (game.inside(x, y) && game.board()[y][x] == player)
                return true;
        }
    }

    return false;
}

// verifier rapidement si une pose peut
// capturer au moins une paire.
//
// Une capture peut modifier plusieurs alignements.
// On ne doit donc pas eliminer ces coups avant
// leur simulation complete par Game::play.
inline bool canCapturePair(const Game& game, Move move, int player) {
    const int opponent = 3 - player;

    if (!game.inside(move.x, move.y) || game.board()[move.y][move.x] != 0)
        return false;

    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            if (dx == 0 && dy == 0)
                continue;

            const int x3 = move.x + 3 * dx;
            const int y3 = move.y + 3 * dy;

            if (!game.inside(x3, y3))
                continue;

            if (game.board()[move.y + dy][move.x + dx] == opponent &&
                game.board()[move.y + 2 * dy][move.x + 2 * dx] == opponent &&
                game.board()[y3][x3] == player)
                return true;
        }
    }

    return false;
}

// comparaison ancien/nouveau filtre tactique.
// false : selection par adjacence uniquement.
// true  : accepte aussi les captures distantes.
//
inline bool attackCandidateProximity(const Game& game, Move move, int player,
                                     bool allowDistantCaptures) {
    return nearAttacker(game, move, player) ||
           (allowDistantCaptures && canCapturePair(game, move, player));
}

// Prouver une victoire en 1, 3 ou 5 demi-coups
// depuis un premier coup imposé.
//
// L'attaquant choisit ses continuations.
// Toutes les reponses legales du defenseur sont
// examinees.
//
// Les coups d'attaque sont filtres : l'algorithme
// est donc incomplet, mais les preuves positives
// reposent sur des simulations exactes.
// une seule finition peut suffire.
//
// Filtre de candidats uniquement : les victoires
// restent verifiees avec Game::play.
//
inline bool hasPotentialSingleFinish(const Game& game, int player) {
    for (int y = 0; y < Game::SIZE; ++y) {
        for (int x = 0; x < Game::SIZE; ++x) {
            if (game.board()[y][x] != 0)
                continue;

            const Move finish{x, y};

            if (ThreatSearch::potentialFiveFinish(game, finish, player) ||
                ThreatSearch::potentialCaptureFinish(game, finish, player))
                return true;
        }
    }

    return false;
}

// verifier une finition potentielle
// sur une case precise, sans parcourir le plateau.
inline bool potentialSingleFinishAt(const Game& game, Move finish, int player) {
    if (!game.inside(finish.x, finish.y) || game.board()[finish.y][finish.x] != 0)
        return false;

    return ThreatSearch::potentialFiveFinish(game, finish, player) ||
           ThreatSearch::potentialCaptureFinish(game, finish, player);
}

// Ne retenir que les nouvelles finitions creees
// par le dernier coup d'attaque.
//
// Une nouvelle ligne de cinq doit traverser ce
// coup : les finitions concernees sont a une
// distance maximale de quatre sur une direction.
//
// Les captures sont conservees sans ce filtre
// car elles peuvent modifier plusieurs lignes.
//
// ATTENTION : ce filtre est volontairement
// incomplet. Il peut manquer une continuation
// qui exploite une menace deja presente.
// Une preuve positive reste soumise a Game::play.
//
inline bool hasNewLocalSingleFinish(const Game& before, const Game& after, Move attack,
                                    int player) {
    if (after.captures[player] > before.captures[player])
        return true;

    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            if (dx == 0 && dy == 0)
                continue;

            for (int distance = 1; distance <= 4; ++distance) {

                Move finish{attack.x + distance * dx, attack.y + distance * dy};

                if (!after.inside(finish.x, finish.y))
                    break;

                if (potentialSingleFinishAt(after, finish, player) &&
                    !potentialSingleFinishAt(before, finish, player))
                    return true;
            }
        }
    }

    return false;
}

inline Result verifyFivePlies(const Game& game, int player, Move firstMove,
                              std::uint64_t maxProbes = 1200000,
                              Clock::time_point deadline = Clock::time_point::max(),
                              bool allowDistantCaptures = false, bool allowSingleFinish = false,
                              bool requireNewSingleFinish = false) {
    Result result;

    if (game.winner != 0 || (player != 1 && player != 2))
        return result;

    const int opponent = 3 - player;

    // Detecter d'abord une victoire plus courte.
    auto shorter = ThreatSearch::verifyTwoTurnWin(game, player, firstMove, maxProbes, deadline,
                                                  false, allowSingleFinish, allowSingleFinish);

    result.probes += shorter.probes;

    if (shorter.exhausted) {
        result.exhausted = true;
        return result;
    }

    if (shorter.forced) {
        result.forced = true;
        result.winningPlies = 3;
        return result;
    }

    Game afterFirst;

    if (!playChecked(game, firstMove, player, afterFirst, result, maxProbes, deadline))
        return result;

    if (afterFirst.winner == player) {
        result.forced = true;
        result.winningPlies = 1;
        return result;
    }

    if (afterFirst.winner != 0)
        return result;

    // Niveau universel : toutes les defenses O2.
    for (int y = 0; y < Game::SIZE; ++y) {
        for (int x = 0; x < Game::SIZE; ++x) {
            if (afterFirst.board()[y][x] != 0)
                continue;

            Game afterReply;

            bool legal =
                playChecked(afterFirst, {x, y}, opponent, afterReply, result, maxProbes, deadline);

            if (result.exhausted)
                return result;

            if (!legal)
                continue;

            ++result.legalReplies;

            // Une seule victoire ou un nul adverse
            // suffit a refuter cette premiere attaque.
            if (afterReply.winner == opponent || afterReply.winner == 3)
                return result;

            if (afterReply.winner == player)
                continue;

            bool covered = false;

            // Un cinq provisoire deja present peut
            // devenir gagnant apres un coup distant.
            // Dans ce cas, garder tous les candidats.
            const bool pendingFive = ThreatSearch::existingFive(afterReply, player);

            // Niveau existentiel : chercher une
            // continuation gagnante X3.
            for (int ay = 0; ay < Game::SIZE && !covered; ++ay) {
                for (int ax = 0; ax < Game::SIZE && !covered; ++ax) {

                    if (afterReply.board()[ay][ax] != 0)
                        continue;

                    Move attack{ax, ay};

                    if (!attackCandidateProximity(afterReply, attack, player, allowDistantCaptures))
                        continue;

                    // ne simuler que les coups
                    // pouvant gagner immediatement,
                    // capturer ou creer une double menace.
                    //
                    // Sans capture, une pose virtuelle
                    // reproduit la geometrie du coup.
                    // Game::play reste indispensable
                    // pour verifier la legalite.
                    if (!pendingFive &&
                        !ThreatSearch::potentialFiveFinish(afterReply, attack, player) &&
                        !canCapturePair(afterReply, attack, player)) {

                        Game preview = afterReply;
                        preview.setCell(ax, ay, player);

                        const bool doubleThreat =
                            ThreatSearch::hasTwoPotentialFiveFinishes(preview, attack, player);

                        const bool singleThreat =
                            allowSingleFinish && !doubleThreat &&
                            (requireNewSingleFinish
                                 ? hasNewLocalSingleFinish(afterReply, preview, attack, player)
                                 : hasPotentialSingleFinish(preview, player));

                        if (!doubleThreat && !singleThreat) {
                            ++result.prefilterRejected;
                            continue;
                        }
                    }

                    Game afterAttack;

                    bool attackLegal = playChecked(afterReply, attack, player, afterAttack, result,
                                                   maxProbes, deadline);

                    if (result.exhausted)
                        return result;

                    if (!attackLegal)
                        continue;

                    ++result.secondMoves;

                    if (afterAttack.winner == player) {
                        covered = true;
                        break;
                    }

                    if (afterAttack.winner != 0)
                        continue;

                    // Limiter les preuves couteuses
                    // aux doubles menaces geometriques.
                    const bool doubleThreat =
                        ThreatSearch::hasTwoPotentialFiveFinishes(afterAttack, attack, player);

                    const bool singleThreat =
                        allowSingleFinish && !doubleThreat &&
                        (requireNewSingleFinish
                             ? hasNewLocalSingleFinish(afterReply, afterAttack, attack, player)
                             : hasPotentialSingleFinish(afterAttack, player));

                    if (!doubleThreat && !singleThreat)
                        continue;

                    if (!available(result, maxProbes, deadline))
                        return result;

                    auto proof = ThreatSearch::verifyTwoTurnWin(
                        afterReply, player, attack, maxProbes - result.probes, deadline,
                        // voie rapide des doubles menaces.
                        //
                        // Double menace : finitions rapides.
                        // Menace simple : finitions exhaustives.
                        //
                        doubleThreat, allowSingleFinish, allowSingleFinish);

                    result.probes += proof.probes;
                    ++result.verifiedThreats;

                    if (proof.exhausted) {
                        result.exhausted = true;
                        return result;
                    }

                    if (proof.forced)
                        covered = true;
                }
            }

            // Au moins une reponse adverse contre
            // laquelle aucune suite n'a ete prouvee.
            if (!covered)
                return result;
        }
    }

    // Eviter de conclure sur une quantification vide.
    if (result.legalReplies > 0) {
        result.forced = true;
        result.winningPlies = 5;
    }

    return result;
}

} // namespace ThreatChain
