#pragma once

#include "game/Game.hpp"
#include "diagnostics/VerificationConfig.hpp"
#include "diagnostics/Profiling.hpp"

#include <chrono>
#include <cstdlib>
#include <cstdint>
#include <vector>

namespace GomokuSearch {

using ProfileClock = std::chrono::steady_clock;

class SearchTimer {
public:
    explicit SearchTimer(TimingBucket* bucket) : bucket_(bucket) {
        if (bucket_) {
            ++bucket_->calls;
            start_ = ProfileClock::now();
        }
    }

    ~SearchTimer() {
        if (bucket_) {
            auto elapsed =
                std::chrono::duration_cast<std::chrono::nanoseconds>(ProfileClock::now() - start_)
                    .count();

            bucket_->nanoseconds += static_cast<std::uint64_t>(elapsed);
        }
    }

private:
    TimingBucket* bucket_;
    ProfileClock::time_point start_{};
};

inline constexpr int WIN_SCORE = 1000000000;
inline constexpr int INF = WIN_SCORE + 10000;

inline void appendDistantEmpties(const Game& game, std::vector<Move>& moves) {
    bool listed[Game::SIZE][Game::SIZE] = {};

    for (Move move : moves) {
        if (game.inside(move.x, move.y))
            listed[move.y][move.x] = true;
    }

    for (int y = 0; y < Game::SIZE; ++y) {
        for (int x = 0; x < Game::SIZE; ++x) {
            if (game.cell(x, y) == 0 && !listed[y][x])
                moves.push_back({x, y});
        }
    }
}

inline bool verifyHashEnabled() {
    constexpr bool verify = GomokuDiagnostics::verifyAlgorithms;
    return verify;
}

} // namespace GomokuSearch
