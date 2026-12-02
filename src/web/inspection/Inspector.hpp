#pragma once

#include <cstdint>
#include <string>

class Game;

namespace Evaluation {
struct BehaviorProfile;
}

namespace Inspector {

std::string hex(std::uint64_t value);

std::string position(const Game& game, int player, const Evaluation::BehaviorProfile& behavior,
                     const std::string& stateJson, int onlyIndex = -1);

} // namespace Inspector
