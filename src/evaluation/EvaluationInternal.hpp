#pragma once

#include "evaluation/Evaluation.hpp"

#include <array>
#include <cstdint>

namespace Evaluation::Detail {

struct Weights {
    int threeOpen = 2500;
    int fourHalf = 16000;
    int fourOpen = 120000;
    int brokenThree = 1800;
    int brokenFour = 14000;
    int captureBase = 700;
    int capturePair = 200;
    int doubleThree = 3500;
};

inline constexpr Weights evaluationWeights{};

constexpr const Weights& weights() noexcept {
    return evaluationWeights;
}

// Meme structure pour l'evaluation complete
// et incrementale, sans dupliquer les calculs.
using Features = Evaluation::LineFeatures;

struct LineDescriptor {
    int x = 0;
    int y = 0;
    int dx = 0;
    int dy = 0;
    int length = 0;
};

struct LineLayout {
    std::array<LineDescriptor, Evaluation::Incremental::LINE_COUNT> lines{};

    std::array<std::array<std::array<int, Game::SIZE>, Game::SIZE>, 4> ids{};

    std::array<std::array<std::array<std::uint32_t, Game::SIZE>, Game::SIZE>, 4> factors{};
};

const LineLayout& lineLayout();

void scanEncodedLine(std::uint32_t code, int count, Features (&features)[3],
                     const int* line = nullptr);

std::uint32_t scanLine(const Game& game, int x, int y, int dx, int dy, Features (&features)[3]);

std::int64_t totalScore(const Game& game, int player, const Features& feature,
                        const BehaviorProfile& behavior);

} // namespace Evaluation::Detail
