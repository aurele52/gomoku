#include "game/GameInternal.hpp"
#include "game/Game.hpp"

#include <array>
#include <cstdint>

using GomokuGame::Timer;
using GomokuGame::timing;
using GomokuGame::dirs;

// Un trois libre doit pouvoir devenir XXXX,
// avec les deux extremites vides, en un coup.
//
// Chaque groupe de trois pierres est compte
// une seule fois, meme si deux extensions
// differentes sont possibles.
namespace {

constexpr std::uint8_t makeThreeEntry(int code) {
    int cells[9]{};

    cells[4] = 1;

    for (int i = 8; i >= 0; --i) {
        if (i == 4)
            continue;

        cells[i] = code % 3;
        code /= 3;
    }

    unsigned seen[4]{};
    int count = 0;

    // Quatre fenetres de six cases :
    // vide + quatre cases internes + vide.
    for (int start = 0; start < 4; ++start) {

        if (cells[start] != 0 || cells[start + 5] != 0)
            continue;

        unsigned mask = 0;
        int stones = 0;
        int blanks = 0;

        for (int i = start + 1; i <= start + 4; ++i) {
            if (cells[i] == 1) {
                mask |= 1U << i;
                ++stones;
            } else if (cells[i] == 0) {
                ++blanks;
            }
        }

        if (stones != 3 || blanks != 1)
            continue;

        bool duplicate = false;

        for (int i = 0; i < count; ++i) {
            if (seen[i] == mask) {
                duplicate = true;
                break;
            }
        }

        if (duplicate)
            continue;

        seen[count++] = mask;

        if (count >= 2)
            return 2;
    }

    return static_cast<std::uint8_t>(count);
}

} // namespace

namespace {

// deux masques de huit bits.
// La case centrale est implicitement occupee.
constexpr auto makeBinaryThreeTable() {
    std::array<std::uint8_t, 65536> result{};

    // Generer uniquement les 6561 configurations valides.
    for (int code = 0; code < 6561; ++code) {
        int remaining = code;

        unsigned own = 0;
        unsigned blocked = 0;

        for (int i = 7; i >= 0; --i) {
            const int state = remaining % 3;
            remaining /= 3;

            if (state == 1)
                own |= 1U << i;
            else if (state == 2)
                blocked |= 1U << i;
        }

        result[(blocked << 8) | own] = makeThreeEntry(code);
    }

    return result;
}

constexpr auto binaryThreeTable = makeBinaryThreeTable();

} // namespace

namespace {

struct LocalThreeMasks {
    unsigned own;
    unsigned blocked;
};

// Masques de neuf cases, centre inclus.
inline LocalThreeMasks extractThreeMasks(const Game& game, Move move, int player, int dx, int dy) {
    const auto& ownRows = player == 1 ? game.blackRows() : game.whiteRows();

    const auto& enemyRows = player == 1 ? game.whiteRows() : game.blackRows();

    constexpr unsigned localMask = 511U;

    // Extraction horizontale en une operation
    // par ligne, avec quatre bits de marge.
    if (dy == 0) {
        constexpr unsigned boardMask = (1U << Game::SIZE) - 1U;

        const unsigned valid = ((boardMask << 4) >> move.x) & localMask;

        const unsigned own = ((ownRows[move.y] << 4) >> move.x) & localMask;

        const unsigned enemy = ((enemyRows[move.y] << 4) >> move.x) & localMask;

        return {own, enemy | (localMask & ~valid)};
    }

    // Verticales et diagonales.
    unsigned own = 1U << 4;
    unsigned blocked = 0;

    for (int offset = -4; offset <= 4; ++offset) {
        if (offset == 0)
            continue;

        const int x = move.x + offset * dx;
        const int y = move.y + offset * dy;

        const unsigned bit = 1U << (offset + 4);

        if (!game.inside(x, y)) {
            blocked |= bit;
            continue;
        }

        const unsigned boardBit = 1U << x;

        if (ownRows[y] & boardBit)
            own |= bit;

        if (enemyRows[y] & boardBit)
            blocked |= bit;
    }

    return {own, blocked};
}

} // namespace

// resultat plafonne a deux.
// Seul le seuil du double-trois est necessaire.
// L'exception par capture est geree par Game::play.
int Game::freeThreeCount(Move move, int player) const {
    Timer timer(timing ? &timing->doubleThree : nullptr);

    if (cell(move.x, move.y) != player)
        return 0;

    int total = 0;

    for (const auto& dir : dirs) {
        const auto masks = extractThreeMasks(*this, move, player, dir[0], dir[1]);

        // Supprimer le bit central des deux masques.
        const unsigned own = (masks.own & 15U) | ((masks.own >> 1) & 240U);

        const unsigned blocked = (masks.blocked & 15U) | ((masks.blocked >> 1) & 240U);

        total += binaryThreeTable[(blocked << 8) | own];

        if (total >= 2)
            return 2;
    }

    return total;
}
