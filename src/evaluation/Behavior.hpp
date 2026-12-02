#pragma once

#include "game/Game.hpp"

#include <algorithm>
#include <array>

namespace Evaluation {

struct BehaviorProfile {
    std::array<int, 3> alignment{};
    std::array<int, 3> capture{};
};

struct PlayerBehavior {
    int moves = 0;
    int alignmentMoves = 0;
    int captureMoves = 0;
};

class BehaviorHistory {
public:
    static constexpr int MIN_MOVES = 4;
    static constexpr int MIN_SIGNALS = 2;
    static constexpr int MAX_BOOST = 10;

    // Called only after a real, legal move.
    void observe(const Game& after, Move move, int player, int previousCaptures) noexcept {
        if ((player != 1 && player != 2) || !after.inside(move.x, move.y) ||
            after.cell(move.x, move.y) != player)
            return;

        auto& current = players_[player];

        ++current.moves;

        if (after.captures[player] > previousCaptures)
            ++current.captureMoves;

        if (formsAlignment(after, move, player))
            ++current.alignmentMoves;
    }

    const PlayerBehavior& stats(int player) const noexcept {
        return players_[player];
    }

    BehaviorProfile profile() const noexcept {
        BehaviorProfile result;

        for (int player = 1; player <= 2; ++player) {
            const auto& current = players_[player];

            const int a = current.alignmentMoves;
            const int c = current.captureMoves;
            const int signals = a + c;

            if (current.moves < MIN_MOVES || signals < MIN_SIGNALS)
                continue;

            result.alignment[player] = MAX_BOOST * std::max(0, a - c) / signals;

            result.capture[player] = MAX_BOOST * std::max(0, c - a) / signals;
        }

        return result;
    }

private:
    std::array<PlayerBehavior, 3> players_{};

    static bool formsAlignment(const Game& game, Move move, int player) noexcept {
        constexpr int directions[4][2] = {{1, 0}, {0, 1}, {1, 1}, {1, -1}};

        for (const auto& direction : directions) {
            int length = 1;

            for (int sign : {-1, 1}) {
                const int dx = direction[0] * sign;
                const int dy = direction[1] * sign;

                int x = move.x + dx;
                int y = move.y + dy;

                while (game.inside(x, y) && game.cell(x, y) == player) {
                    ++length;
                    x += dx;
                    y += dy;
                }
            }

            if (length >= 3)
                return true;
        }

        return false;
    }
};

} // namespace Evaluation
