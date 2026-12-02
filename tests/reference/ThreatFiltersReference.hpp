#pragma once

#include "game/Game.hpp"

namespace ThreatFiltersReference {

// Filtre rapide : un quatre consecutif dont les deux
// extremites sont libres, cree par le dernier coup.
// C'est seulement un candidat a une victoire forcee.
// Les captures et toutes les defenses sont ensuite
// verifiees par verifyTwoTurnWin.
inline bool openFourThroughMove(const Game& game, Move move, int player) {
    if (!game.inside(move.x, move.y) || game.board()[move.y][move.x] != player)
        return false;

    const int directions[4][2] = {{1, 0}, {0, 1}, {1, 1}, {1, -1}};

    for (const auto& direction : directions) {
        const int dx = direction[0];
        const int dy = direction[1];

        int backward = 0;
        int forward = 0;

        while (game.inside(move.x - (backward + 1) * dx, move.y - (backward + 1) * dy) &&
               game.board()[move.y - (backward + 1) * dy][move.x - (backward + 1) * dx] == player) {
            ++backward;
        }

        while (game.inside(move.x + (forward + 1) * dx, move.y + (forward + 1) * dy) &&
               game.board()[move.y + (forward + 1) * dy][move.x + (forward + 1) * dx] == player) {
            ++forward;
        }

        if (backward + forward + 1 != 4)
            continue;

        int x1 = move.x - (backward + 1) * dx;
        int y1 = move.y - (backward + 1) * dy;
        int x2 = move.x + (forward + 1) * dx;
        int y2 = move.y + (forward + 1) * dy;

        if (game.inside(x1, y1) && game.inside(x2, y2) && game.board()[y1][x1] == 0 &&
            game.board()[y2][x2] == 0)
            return true;
    }

    return false;
}

} // namespace ThreatFiltersReference
