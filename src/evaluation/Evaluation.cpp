#include "evaluation/EvaluationInternal.hpp"
#include "evaluation/Behavior.hpp"
#include "game/Game.hpp"
#include <cstdint>

#include <algorithm>

namespace Evaluation::Detail {

std::int64_t totalScore(const Game& game, int player, const Features& feature,
                        const Evaluation::BehaviorProfile& behavior) {
    int pairs = game.captures[player] / 2;

    std::int64_t score = feature.patterns;

    // Les captures réalisées ont une valeur croissante.
    score += static_cast<std::int64_t>(weights().capturePair) * pairs + 150LL * pairs * pairs;

    // Une capture potentielle devient critique
    // lorsqu'une seule paire manque pour gagner.
    score += static_cast<std::int64_t>(feature.captureMoves) *
             (pairs >= 4 ? 80000 : weights().captureBase + 250 * pairs);

    // Bonus pour les menaces combinées.
    if (feature.openFours > 0 && feature.freeThrees > 0)
        score += 20000;

    if (feature.openFours >= 2)
        score += 70000;

    if (feature.freeThrees >= 2)
        score += weights().doubleThree;

    // Adaptation based on observed real moves.
    // The profile remains constant during a search.
    if (behavior.alignment[player] != 0) {
        score += feature.patterns * behavior.alignment[player] / 100;
    }

    // Preserve the critical winning-capture weight.
    if (pairs < 4 && behavior.capture[player] != 0) {
        const std::int64_t potential =
            static_cast<std::int64_t>(feature.captureMoves) * (weights().captureBase + 250 * pairs);

        score += potential * behavior.capture[player] / 100;
    }

    return score;
}

} // namespace Evaluation::Detail

namespace Evaluation {

using Detail::Features;
using Detail::scanLine;
using Detail::totalScore;

int score(const Game& game, int player, const BehaviorProfile& behavior) {
    Features features[3]{};

    constexpr int directions[4][2] = {{1, 0}, {0, 1}, {1, 1}, {1, -1}};

    for (int y = 0; y < Game::SIZE; ++y) {
        for (int x = 0; x < Game::SIZE; ++x) {
            for (const auto& direction : directions) {
                int dx = direction[0];
                int dy = direction[1];

                // Commencer uniquement au debut
                // de chaque ligne dans cette direction.
                if (game.inside(x - dx, y - dy))
                    continue;

                scanLine(game, x, y, dx, dy, features);
            }
        }
    }

    std::int64_t difference = totalScore(game, player, features[player], behavior) -
                              totalScore(game, 3 - player, features[3 - player], behavior);

    // Les victoires definitives sont reconnues
    // separement par Negamax.
    constexpr std::int64_t limit = 500000000;

    return static_cast<int>(std::clamp(difference, -limit, limit));
}

} // namespace Evaluation
