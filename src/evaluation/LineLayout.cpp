#include "evaluation/EvaluationInternal.hpp"
#include "evaluation/Evaluation.hpp"
#include "game/Game.hpp"
#include <array>
#include <cstdint>

#include <stdexcept>

namespace Evaluation::Detail {

namespace {

// indexation des 112 lignes.
// Chaque case appartient a une ligne dans
// chacune des quatre directions.
constexpr auto makePowersOfThree() {
    std::array<std::uint32_t, Game::SIZE> values{};

    values[0] = 1;

    for (int i = 1; i < Game::SIZE; ++i)
        values[i] = values[i - 1] * 3U;

    return values;
}

constexpr auto powersOfThree = makePowersOfThree();

} // namespace

const LineLayout& lineLayout() {
    static const LineLayout layout = [] {
        LineLayout result{};

        constexpr int directions[4][2] = {{1, 0}, {0, 1}, {1, 1}, {1, -1}};

        auto inside = [](int x, int y) {
            return x >= 0 && x < Game::SIZE && y >= 0 && y < Game::SIZE;
        };

        int count = 0;

        for (int y = 0; y < Game::SIZE; ++y) {
            for (int x = 0; x < Game::SIZE; ++x) {
                for (int d = 0; d < 4; ++d) {
                    const int dx = directions[d][0];
                    const int dy = directions[d][1];

                    if (inside(x - dx, y - dy))
                        continue;

                    if (count >= Evaluation::Incremental::LINE_COUNT)
                        throw std::logic_error("Trop de lignes");

                    int length = 0;

                    while (inside(x + length * dx, y + length * dy))
                        ++length;

                    result.lines[count] = {x, y, dx, dy, length};

                    int xx = x;
                    int yy = y;

                    for (int k = 0; k < length; ++k) {
                        result.ids[d][yy][xx] = count;

                        result.factors[d][yy][xx] = powersOfThree[length - 1 - k];

                        xx += dx;
                        yy += dy;
                    }

                    ++count;
                }
            }
        }

        if (count != Evaluation::Incremental::LINE_COUNT)
            throw std::logic_error("Nombre de lignes incorrect");

        return result;
    }();

    return layout;
}

} // namespace Evaluation::Detail
