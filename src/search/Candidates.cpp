#include "search/Search.hpp"
#include "game/Game.hpp"
#include <cstddef>
#include <vector>
#include "search/SearchInternal.hpp"
#include "search/MoveOrdering.hpp"

#include <algorithm>
#include <array>
#include <cstdint>

using namespace GomokuSearch;

std::vector<Move> Search::candidates(const Game& game, int player, int ply) const {
    std::vector<Move> moves;
    generateCandidates(game, player, ply, moves);
    return moves;
}

void Search::generateCandidates(const Game& game, int player, int ply,
                                std::vector<Move>& moves) const {
    SearchTimer timer(activeTiming_ ? &activeTiming_->candidates : nullptr);

    moves.clear();
    moves.reserve(64);

    {
        SearchTimer gatherTimer(activeTiming_ ? &activeTiming_->candidateGather : nullptr);

        Game::Rows unavailable{};
        bool hasStones = false;

        constexpr std::uint32_t validMask = (1U << Game::SIZE) - 1U;

        const auto& black = game.blackRows();
        const auto& white = game.whiteRows();

        // Cases occupees ou deja ajoutees.
        for (int y = 0; y < Game::SIZE; ++y)
            unavailable[y] = black[y] | white[y];

        for (int y = 0; y < Game::SIZE; ++y) {
            std::uint32_t occupied = black[y] | white[y];

            while (occupied != 0) {
                const int x = __builtin_ctz(occupied);

                occupied &= occupied - 1U;
                hasStones = true;

                const std::uint32_t bit = 1U << x;

                const std::uint32_t neighbours = (bit | (bit << 1) | (bit >> 1)) & validMask;

                const int firstY = std::max(0, y - 1);
                const int lastY = std::min(Game::SIZE - 1, y + 1);

                // Conserver l'ordre deterministe.
                for (int ny = firstY; ny <= lastY; ++ny) {
                    std::uint32_t candidateBits = neighbours & ~unavailable[ny];

                    unavailable[ny] |= candidateBits;

                    while (candidateBits != 0) {
                        const int nx = __builtin_ctz(candidateBits);

                        candidateBits &= candidateBits - 1U;

                        moves.push_back({nx, ny});
                    }
                }
            }
        }

        if (!hasStones)
            moves.push_back({Game::SIZE / 2, Game::SIZE / 2});
    }

    struct RankedCandidate {
        int priority;
        std::uint8_t x;
        std::uint8_t y;
    };

    static_assert(sizeof(RankedCandidate) == 8);

    std::array<RankedCandidate, Game::SIZE * Game::SIZE> ranked;

    std::size_t rankedCount = 0;

    {
        SearchTimer priorityTimer(activeTiming_ ? &activeTiming_->candidatePriority : nullptr);

#if !defined(__AVX2__)
        // calcul groupe rentable en portable.
        // En native, conserver les rayons specialises.
        BatchPriorityScores batchScores;

        const bool useBatch = moves.size() >= 96;

        if (useBatch)
            batchTacticalPriority(game, moves, player, batchScores);
#endif

        for (Move move : moves) {

#if !defined(__AVX2__)
            int priority = useBatch ? batchScores[move.y * Game::SIZE + move.x]
                                    : tacticalPriority(game, move, player);
#else
            int priority = tacticalPriority(game, move, player);
#endif

            if (ply >= 0 && ply < MAX_KILLER_PLY && (player == 1 || player == 2)) {

                const auto& killers = killers_[ply];

                if (killers[0].x == move.x && killers[0].y == move.y)
                    priority += 20000;
                else if (killers[1].x == move.x && killers[1].y == move.y)
                    priority += 10000;

                priority += history_[player][move.y * Game::SIZE + move.x];
            }

            ranked[rankedCount] = {priority, static_cast<std::uint8_t>(move.x),
                                   static_cast<std::uint8_t>(move.y)};

            ++rankedCount;
        }
    }

    {
        SearchTimer sortTimer(activeTiming_ ? &activeTiming_->candidateSort : nullptr);

        // tri par insertion stable, sans allocation.
        for (std::size_t i = 1; i < rankedCount; ++i) {

            const auto value = ranked[i];
            std::size_t j = i;

            // Comparaison stricte : les egalites
            // conservent leur ordre de generation.
            while (j > 0 && ranked[j - 1].priority < value.priority) {

                ranked[j] = ranked[j - 1];
                --j;
            }

            ranked[j] = value;
        }
    }

    {
        SearchTimer outputTimer(activeTiming_ ? &activeTiming_->candidateOutput : nullptr);

        for (std::size_t i = 0; i < rankedCount; ++i)
            moves[i] = {ranked[i].x, ranked[i].y};
    }
}
