#pragma once

#include "game/Game.hpp"
#include "diagnostics/Timer.hpp"

#include <chrono>

namespace GomokuGame {

extern thread_local GameTiming* timing;
using Clock = std::chrono::steady_clock;

using GomokuDiagnostics::Timer;

inline constexpr int dirs[4][2] = {{1, 0}, {0, 1}, {1, 1}, {1, -1}};

} // namespace GomokuGame
