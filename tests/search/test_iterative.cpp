#include "game/Game.hpp"
#include "search/Search.hpp"

#include <iostream>
#include <stdexcept>
#include <vector>

void require(bool condition, const char* message) {
    if (!condition)
        throw std::runtime_error(message);
}

Game position() {
    Game game;

    const std::vector<Move> moves = {{9, 9}, {10, 10}, {9, 10}, {10, 9}, {8, 8}, {11, 11}};

    for (std::size_t i = 0; i < moves.size(); ++i) {
        require(game.play(moves[i], static_cast<int>(i % 2) + 1), "Ouverture invalide");
    }

    return game;
}

void verifyLegal(const Game& game, Move move) {
    Game next = game;
    require(next.play(move, 1), "Coup illegal");
}

int main() {
    try {
        Game game = position();

        Search fixed(4);
        Search iterative(4);

        auto a = fixed.bestMove(game, 1);
        auto b = iterative.bestMoveTimed(game, 1, 2000);

        require(b.reachedDepth == 4, "P4 progressive non terminee");

        require(a.score == b.score, "Score P4 incorrect");

        verifyLegal(game, b.move);

        std::cout << "PASS: P4 progressive"
                  << " score=" << b.score << " depth=" << b.reachedDepth
                  << " time=" << b.milliseconds << "ms\n";

        Search limited(6);
        auto c = limited.bestMoveTimed(game, 1, 25);

        verifyLegal(game, c.move);

        require(c.reachedDepth >= 0 && c.reachedDepth <= 6, "Profondeur incorrecte");

        std::cout << "PASS: budget 25ms"
                  << " depth=" << c.reachedDepth << " timeout=" << c.timedOut
                  << " time=" << c.milliseconds << "ms\n";

        std::cout << "ITERATIVE_SEARCH_TEST=PASS\n";
    } catch (const std::exception& error) {
        std::cerr << "FAIL: " << error.what() << '\n';
        return 1;
    }

    return 0;
}
