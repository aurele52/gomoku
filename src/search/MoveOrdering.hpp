#pragma once

#include "game/Game.hpp"

#include <array>
#include <vector>

namespace GomokuSearch {

// Priorite tactique : captures et alignements continus.
// Classement uniquement : aucun coup n'est elimine.

template <int DX, int DY>
inline void evaluatePriorityRay(const Game& game, Move move, int player, int& own, int& enemy,
                                int& ownCapture, int& enemyCapture) {
    const int other = 3 - player;

    int x = move.x + DX;
    int y = move.y + DY;

    if (!game.inside(x, y))
        return;

    const int stone = game.cell(x, y);

    if (stone != player && stone != other)
        return;

    int length = 1;

    x += DX;
    y += DY;

    if (game.inside(x, y) && game.cell(x, y) == stone) {

        length = 2;

        x += DX;
        y += DY;

        if (game.inside(x, y)) {

            const int third = game.cell(x, y);

            if (third == stone) {

                length = 3;

                x += DX;
                y += DY;

                if (game.inside(x, y) && game.cell(x, y) == stone)
                    length = 4;
            } else if (third == 3 - stone) {

                if (stone == other)
                    ownCapture += 2;
                else
                    enemyCapture += 2;
            }
        }
    }

    if (stone == player)
        own += length;
    else
        enemy += length;
}

template <int DX, int DY>
inline void evaluatePriorityDirection(const Game& game, Move move, int player, int& score,
                                      int& ownCapture, int& enemyCapture) {
    int own = 1;
    int enemy = 1;

    evaluatePriorityRay<-DX, -DY>(game, move, player, own, enemy, ownCapture, enemyCapture);

    evaluatePriorityRay<DX, DY>(game, move, player, own, enemy, ownCapture, enemyCapture);

    if (own >= 5)
        score += 30000000;
    else if (own == 4)
        score += 30000;
    else if (own == 3)
        score += 3000;
    else if (own == 2)
        score += 200;

    if (enemy >= 5)
        score += 25000000;
    else if (enemy == 4)
        score += 35000;
    else if (enemy == 3)
        score += 4000;
    else if (enemy == 2)
        score += 250;
}

#if !defined(__AVX2__)

// calcul des menaces par ligne.
constexpr unsigned priorityBoardMask = (1U << Game::SIZE) - 1U;

inline unsigned shiftedPriorityRow(const Game::Rows& rows, int y, int dx, int dy, int distance) {
    const int ny = y + dy * distance;

    if (ny < 0 || ny >= Game::SIZE)
        return 0;

    const unsigned row = rows[ny];
    const int shift = dx * distance;

    if (shift >= 0)
        return row >> shift;

    return (row << (-shift)) & priorityBoardMask;
}

struct PriorityRayMasks {
    unsigned first;
    unsigned second;
    unsigned third;
    unsigned fourth;
};

inline PriorityRayMasks priorityRayMasks(const Game::Rows& rows, int y, int dx, int dy) {
    PriorityRayMasks result{};

    result.first = shiftedPriorityRow(rows, y, dx, dy, 1);

    result.second = result.first & shiftedPriorityRow(rows, y, dx, dy, 2);

    result.third = result.second & shiftedPriorityRow(rows, y, dx, dy, 3);

    result.fourth = result.third & shiftedPriorityRow(rows, y, dx, dy, 4);

    return result;
}

struct PriorityAlignmentMasks {
    unsigned two;
    unsigned three;
    unsigned four;
    unsigned five;
};

inline PriorityAlignmentMasks priorityAlignments(const PriorityRayMasks& p,
                                                 const PriorityRayMasks& n) {
    return {p.first | n.first,

            p.second | n.second | (p.first & n.first),

            p.third | n.third | (p.second & n.first) | (p.first & n.second),

            p.fourth | n.fourth | (p.third & n.first) | (p.second & n.second) |
                (p.first & n.third)};
}

using BatchPriorityScores = std::array<int, Game::SIZE * Game::SIZE>;

// G1 : accumulation scalaire uniquement
// sur les bits effectivement presents.
struct ScalarPriorityRow {

    std::array<int, Game::SIZE> score{};
    std::array<int, Game::SIZE> ownCaptures{};
    std::array<int, Game::SIZE> enemyCaptures{};

    void addScore(unsigned mask, int value) {
        while (mask) {
            const int x = __builtin_ctz(mask);
            mask &= mask - 1U;
            score[x] += value;
        }
    }

    void addCapture(unsigned mask, bool own) {

        auto& counts = own ? ownCaptures : enemyCaptures;

        const int value = own ? 24000 : 22000;

        while (mask) {
            const int x = __builtin_ctz(mask);
            mask &= mask - 1U;
            ++counts[x];
            score[x] += value;
        }
    }

    void finish(unsigned candidates, int ownBefore, int enemyBefore, int* output) const {
        while (candidates) {
            const int x = __builtin_ctz(candidates);
            candidates &= candidates - 1U;

            int value = score[x];

            if (ownBefore + 2 * ownCaptures[x] >= 10)
                value += 50000000;

            if (enemyBefore + 2 * enemyCaptures[x] >= 10)
                value += 40000000;

            output[x] = value;
        }
    }
};

using ActivePriorityRow = ScalarPriorityRow;

inline void batchTacticalPriority(const Game& game, const std::vector<Move>& moves, int player,
                                  BatchPriorityScores& output) {
    if (player != 1 && player != 2) {
        output.fill(0);
        return;
    }

    Game::Rows wanted{};

    for (Move move : moves)
        wanted[move.y] |= 1U << move.x;

    const int other = 3 - player;

    const auto& ownRows = player == 1 ? game.blackRows() : game.whiteRows();

    const auto& enemyRows = player == 1 ? game.whiteRows() : game.blackRows();

    constexpr int directions[4][2] = {{1, 0}, {0, 1}, {1, 1}, {1, -1}};

    for (int y = 0; y < Game::SIZE; ++y) {

        const unsigned candidates = wanted[y];

        if (candidates == 0)
            continue;

        ActivePriorityRow result{};

        for (const auto& direction : directions) {

            const int dx = direction[0];
            const int dy = direction[1];

            const auto op = priorityRayMasks(ownRows, y, dx, dy);

            const auto on = priorityRayMasks(ownRows, y, -dx, -dy);

            const auto ep = priorityRayMasks(enemyRows, y, dx, dy);

            const auto en = priorityRayMasks(enemyRows, y, -dx, -dy);

            const auto own = priorityAlignments(op, on);

            const auto enemy = priorityAlignments(ep, en);

            // Bonus cumulatifs :
            // les scores finaux restent inchanges.
            result.addScore(own.two & candidates, 200);

            result.addScore(own.three & candidates, 2800);

            result.addScore(own.four & candidates, 27000);

            result.addScore(own.five & candidates, 29970000);

            result.addScore(enemy.two & candidates, 250);

            result.addScore(enemy.three & candidates, 3750);

            result.addScore(enemy.four & candidates, 31000);

            result.addScore(enemy.five & candidates, 24965000);

            // Deux adversaires puis un allie.
            result.addCapture(ep.second & shiftedPriorityRow(ownRows, y, dx, dy, 3) & candidates,
                              true);

            result.addCapture(en.second & shiftedPriorityRow(ownRows, y, -dx, -dy, 3) & candidates,
                              true);

            // Capture potentielle adverse.
            result.addCapture(op.second & shiftedPriorityRow(enemyRows, y, dx, dy, 3) & candidates,
                              false);

            result.addCapture(
                on.second & shiftedPriorityRow(enemyRows, y, -dx, -dy, 3) & candidates, false);
        }

        result.finish(candidates, game.captures[player], game.captures[other],
                      output.data() + y * Game::SIZE);
    }
}

#endif

inline int tacticalPriority(const Game& game, Move move, int player) {
    if (player != 1 && player != 2)
        return 0;

    const int other = 3 - player;

    int score = 0;
    int ownCapture = 0;
    int enemyCapture = 0;

    evaluatePriorityDirection<1, 0>(game, move, player, score, ownCapture, enemyCapture);

    evaluatePriorityDirection<0, 1>(game, move, player, score, ownCapture, enemyCapture);

    evaluatePriorityDirection<1, 1>(game, move, player, score, ownCapture, enemyCapture);

    evaluatePriorityDirection<1, -1>(game, move, player, score, ownCapture, enemyCapture);

    if (game.captures[player] + ownCapture >= 10)
        score += 50000000;

    if (game.captures[other] + enemyCapture >= 10)
        score += 40000000;

    score += ownCapture * 12000;
    score += enemyCapture * 11000;

    return score;
}

} // namespace GomokuSearch
