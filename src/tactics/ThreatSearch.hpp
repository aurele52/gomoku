#pragma once

#include "game/Game.hpp"
#include "game/ScopedMove.hpp"

#include <chrono>
#include <cstdint>
#include <vector>

namespace ThreatSearch {

struct Result {
    bool forced = false;
    bool exhausted = false;
    Move firstMove{};
    std::uint64_t probes = 0;
    std::uint64_t legalReplies = 0;
    std::uint64_t winningFinishes = 0;
};

// Simuler un coup avec un budget de simulations.
// Le resultat est inconclusif si le budget est epuise.
inline bool probe(const Game& position, Move move, int player, Game& next, Result& result,
                  std::uint64_t maxProbes, std::chrono::steady_clock::time_point deadline) {
    if (result.probes >= maxProbes || std::chrono::steady_clock::now() >= deadline) {
        result.exhausted = true;
        return false;
    }

    next = position;
    ++result.probes;

    return next.play(move, player);
}

// reserver une simulation sans copier Game.
inline bool reserveProbe(Result& result, std::uint64_t maxProbes,
                         std::chrono::steady_clock::time_point deadline) {
    if (result.probes >= maxProbes || std::chrono::steady_clock::now() >= deadline) {
        result.exhausted = true;
        return false;
    }

    ++result.probes;
    return true;
}

// filtre geometrique pour les doubles menaces.
//
// Cherche deux cases distinctes qui, apres une pose,
// creeraient cinq pierres consecutives contenant le
// dernier coup de l'attaquant.
//
// Ce filtre est seulement une condition necessaire
// pour les combinaisons recherchees : il n'est pas
// une preuve de victoire.
//
// Les captures, le double-trois et les defenses sont
// verifies ensuite par verifyTwoTurnWin.
//
inline bool hasTwoPotentialFiveFinishes(const Game& game, Move move, int player) {
    if (!game.inside(move.x, move.y) || game.cell(move.x, move.y) != player)
        return false;

    const int directions[4][2] = {{1, 0}, {0, 1}, {1, 1}, {1, -1}};

    bool seen[Game::SIZE][Game::SIZE] = {};
    int finishes = 0;

    for (const auto& direction : directions) {
        int dx = direction[0];
        int dy = direction[1];

        for (int offset = -4; offset <= 4; ++offset) {
            if (offset == 0)
                continue;

            int x = move.x + offset * dx;
            int y = move.y + offset * dy;

            if (!game.inside(x, y) || game.cell(x, y) != 0)
                continue;

            int backward = 0;
            int forward = 0;

            while (game.inside(x - (backward + 1) * dx, y - (backward + 1) * dy) &&
                   game.cell(x - (backward + 1) * dx, y - (backward + 1) * dy) == player)
                ++backward;

            while (game.inside(x + (forward + 1) * dx, y + (forward + 1) * dy) &&
                   game.cell(x + (forward + 1) * dx, y + (forward + 1) * dy) == player)
                ++forward;

            // Le cinq doit inclure le premier coup.
            bool includesFirst = offset < 0 ? forward >= -offset : backward >= offset;

            if (backward + forward + 1 < 5 || !includesFirst || seen[y][x])
                continue;

            seen[y][x] = true;
            ++finishes;

            if (finishes >= 2)
                return true;
        }
    }

    return false;
}

// filtres rapides des victoires immediates.
// Game::play reste l'arbitre final.
//

// Verifier si un premier coup garantit une victoire
// lors du prochain tour du joueur, quelle que soit
// la reponse legale adverse.
//
inline Result verifyTwoTurnWin(
    const Game& game, int player, Move firstMove, std::uint64_t maxProbes = 4000,
    std::chrono::steady_clock::time_point deadline = std::chrono::steady_clock::time_point::max()) {
    Result result;
    result.firstMove = firstMove;

    if (game.winner != 0 || (player != 1 && player != 2))
        return result;

    const int opponent = 3 - player;

    // un seul plateau de travail.
    if (!reserveProbe(result, maxProbes, deadline))
        return result;

    Game working = game;

    ScopedMove first(working, firstMove, player);

    if (!first)
        return result;

    // Les victoires immediates sont deja traitees
    // ailleurs. Ici nous cherchons une combinaison.
    if (working.winner != 0)
        return result;

    // Repertorier toutes les cases qui feraient gagner
    // le joueur immediatement au tour suivant.
    std::vector<Move> winningMoves;

    for (int y = 0; y < Game::SIZE; ++y) {
        for (int x = 0; x < Game::SIZE; ++x) {
            if (working.cell(x, y) != 0)
                continue;

            if (!reserveProbe(result, maxProbes, deadline))
                return result;

            ScopedMove finish(working, {x, y}, player);

            if (finish && working.winner == player)
                winningMoves.push_back({x, y});
        }
    }

    result.winningFinishes = winningMoves.size();

    if (winningMoves.size() < 2)
        return result;

    // Explorer TOUTES les reponses legales adverses.
    for (int y = 0; y < Game::SIZE; ++y) {
        for (int x = 0; x < Game::SIZE; ++x) {
            if (working.cell(x, y) != 0)
                continue;

            if (!reserveProbe(result, maxProbes, deadline))
                return result;

            ScopedMove reply(working, {x, y}, opponent);

            if (!reply)
                continue;

            ++result.legalReplies;

            // Une victoire adverse ou un nul invalide
            // la preuve de victoire forcee.
            if (working.winner == opponent || working.winner == 3)
                return result;

            // Le joueur a deja gagne, notamment
            // par resolution d'un cinq precedent.
            if (working.winner == player)
                continue;

            bool canFinish = false;

            for (Move finishMove : winningMoves) {
                if (working.cell(finishMove.x, finishMove.y) != 0)
                    continue;

                if (!reserveProbe(result, maxProbes, deadline))
                    return result;

                ScopedMove finish(working, finishMove, player);

                if (finish && working.winner == player) {
                    canFinish = true;
                    break;
                }
            }

            // Au moins une defense empeche toutes
            // les fins gagnantes examinees.
            if (!canFinish)
                return result;
        }
    }

    // Eviter une preuve vacue sans reponse adverse.
    result.forced = result.legalReplies > 0;

    return result;
}

} // namespace ThreatSearch
