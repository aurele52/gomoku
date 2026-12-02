#pragma once

#include "game/Game.hpp"
#include "diagnostics/VerificationConfig.hpp"

#include <cstdlib>
#include <cstdint>
#include <stdexcept>

namespace GomokuSearch {

// menace critique dans la position.
// Une possibilite de cinq avec quatre pierres doit
// etre traitee sans reduction.
inline bool referenceLmrCriticalLine(const Game& game) {
    constexpr int dirs[4][2] = {{1, 0}, {0, 1}, {1, 1}, {1, -1}};

    for (int y = 0; y < Game::SIZE; ++y) {
        for (int x = 0; x < Game::SIZE; ++x) {
            for (const auto& d : dirs) {
                if (!game.inside(x + 4 * d[0], y + 4 * d[1]))
                    continue;

                int counts[3] = {};

                for (int k = 0; k < 5; ++k) {
                    int stone = game.cell(x + k * d[0], y + k * d[1]);
                    ++counts[stone];
                }

                if (counts[0] != 0 &&
                    ((counts[1] >= 4 && counts[2] == 0) || (counts[2] >= 4 && counts[1] == 0)))
                    return true;
            }
        }
    }
    return false;
}

// detection binaire des fenetres
// contenant exactement quatre pierres et une case vide.
//
// Chaque bit represente une fenetre de cinq cases.
// Les cases hors plateau ne sont jamais considerees
// comme des cases vides.

inline bool lmrFourWithEmpty(std::uint32_t a, std::uint32_t b, std::uint32_t c, std::uint32_t d,
                             std::uint32_t e, std::uint32_t ea, std::uint32_t eb, std::uint32_t ec,
                             std::uint32_t ed, std::uint32_t ee) noexcept {
    const std::uint32_t ab = a & b;
    const std::uint32_t de = d & e;

    return ((ea & b & c & de) | (a & eb & c & de) | (ab & ec & de) | (ab & c & ed & e) |
            (ab & c & d & ee)) != 0;
}

template <int DX, int DY>
bool lmrCriticalDirection(const Game::Rows& own, const Game::Rows& empty) noexcept {
    constexpr int limit = DY == 0 ? Game::SIZE : Game::SIZE - 4;

    for (int y = 0; y < limit; ++y) {
        std::uint32_t a = own[y];
        std::uint32_t b = own[y + DY];
        std::uint32_t c = own[y + 2 * DY];
        std::uint32_t d = own[y + 3 * DY];
        std::uint32_t e = own[y + 4 * DY];

        std::uint32_t ea = empty[y];
        std::uint32_t eb = empty[y + DY];
        std::uint32_t ec = empty[y + 2 * DY];
        std::uint32_t ed = empty[y + 3 * DY];
        std::uint32_t ee = empty[y + 4 * DY];

        if constexpr (DX == 1) {
            b >>= 1;
            c >>= 2;
            d >>= 3;
            e >>= 4;

            eb >>= 1;
            ec >>= 2;
            ed >>= 3;
            ee >>= 4;
        } else if constexpr (DX == -1) {
            b <<= 1;
            c <<= 2;
            d <<= 3;
            e <<= 4;

            eb <<= 1;
            ec <<= 2;
            ed <<= 3;
            ee <<= 4;
        }

        if (lmrFourWithEmpty(a, b, c, d, e, ea, eb, ec, ed, ee))
            return true;
    }

    return false;
}

inline bool binaryLmrCriticalLine(const Game& game) noexcept {
    constexpr std::uint32_t full = (1U << Game::SIZE) - 1U;

    const auto& black = game.blackRows();
    const auto& white = game.whiteRows();

    Game::Rows empty;

    for (int y = 0; y < Game::SIZE; ++y)
        empty[y] = full & ~(black[y] | white[y]);

    return lmrCriticalDirection<1, 0>(black, empty) || lmrCriticalDirection<1, 0>(white, empty) ||
           lmrCriticalDirection<0, 1>(black, empty) || lmrCriticalDirection<0, 1>(white, empty) ||
           lmrCriticalDirection<1, 1>(black, empty) || lmrCriticalDirection<1, 1>(white, empty) ||
           lmrCriticalDirection<-1, 1>(black, empty) || lmrCriticalDirection<-1, 1>(white, empty);
}

inline bool lmrCriticalLine(const Game& game) {
    const bool result = binaryLmrCriticalLine(game);

    constexpr bool verify = GomokuDiagnostics::verifyAlgorithms;

    if (verify && result != referenceLmrCriticalLine(game))
        throw std::logic_error("critical line mismatch");

    return result;
}

// verifier les motifs de cinq cases
// traversant le coup, y compris les trous.
//
// Proteger :
// - la creation d'une menace de trois ou plus ;
// - le blocage d'une menace adverse de trois ou plus.
//
inline bool referenceLmrForcingMove(const Game& before, const Game& after, Move move, int player) {
    constexpr int dirs[4][2] = {{1, 0}, {0, 1}, {1, 1}, {1, -1}};

    const int enemy = 3 - player;

    for (const auto& d : dirs) {
        for (int offset = -4; offset <= 0; ++offset) {
            int x = move.x + offset * d[0];
            int y = move.y + offset * d[1];

            if (!before.inside(x, y) || !before.inside(x + 4 * d[0], y + 4 * d[1]))
                continue;

            int ownAfter = 0;
            int enemyAfter = 0;
            int ownBefore = 0;
            int enemyBefore = 0;

            for (int k = 0; k < 5; ++k) {
                int yy = y + k * d[1];
                int xx = x + k * d[0];

                int a = after.cell(xx, yy);
                int b = before.cell(xx, yy);

                ownAfter += (a == player);
                enemyAfter += (a == enemy);
                ownBefore += (b == player);
                enemyBefore += (b == enemy);
            }

            if (ownAfter >= 3 && enemyAfter == 0)
                return true;

            if (enemyBefore >= 3 && ownBefore == 0)
                return true;
        }
    }

    return false;
}

// verification differentielle facultative.
inline bool verifyLmrEnabled() {
    constexpr bool enabled = GomokuDiagnostics::verifyAlgorithms;

    return enabled;
}

// classification LMR sans plateau parent.
//
// Contrat : coup legal sans capture.
// Chaque fenetre contient la pierre nouvellement posee.
//
// ownBefore   = ownAfter - 1
// enemyBefore = enemyAfter
inline bool lmrForcingMoveAfter(const Game& after, Move move, int player) {
    constexpr int dirs[4][2] = {{1, 0}, {0, 1}, {1, 1}, {1, -1}};

    const int enemy = 3 - player;

    for (const auto& d : dirs) {
        for (int offset = -4; offset <= 0; ++offset) {
            const int x = move.x + offset * d[0];
            const int y = move.y + offset * d[1];

            if (!after.inside(x, y) || !after.inside(x + 4 * d[0], y + 4 * d[1]))
                continue;

            int own = 0;
            int opposing = 0;

            for (int k = 0; k < 5; ++k) {
                const int stone = after.cell(x + k * d[0], y + k * d[1]);

                own += (stone == player);
                opposing += (stone == enemy);
            }

            // Creation d'une menace propre.
            if (own >= 3 && opposing == 0)
                return true;

            // Blocage d'une menace adverse.
            // La seule pierre propre est celle posee.
            if (opposing >= 3 && own == 1)
                return true;
        }
    }

    return false;
}

} // namespace GomokuSearch
