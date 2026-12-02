#include "game/Game.hpp"
#include "search/Search.hpp"

#include <iostream>
#include <stdexcept>
#include <vector>

void require(bool condition, const char* message) {
    if (!condition)
        throw std::runtime_error(message);
}

Game buildPosition() {
    Game game;

    const std::vector<Move> moves = {{9, 9}, {10, 10}, {9, 10}, {10, 9}, {8, 8}, {11, 11}};

    for (std::size_t i = 0; i < moves.size(); ++i) {
        int player = static_cast<int>(i % 2) + 1;
        require(game.play(moves[i], player), "Ouverture invalide");
    }

    return game;
}

void testBudget(const Game& game, int budgetMs) {
    Search progressive(7);

    SearchResult result = progressive.bestMoveTimed(game, 1, budgetMs);

    Game next = game;

    require(next.play(result.move, 1), "Coup progressif illegal");

    require(result.reachedDepth >= 0 && result.reachedDepth <= 7, "Profondeur atteinte incorrecte");

    std::cout << "BUDGET=" << budgetMs << "ms profondeur=" << result.reachedDepth
              << " temps=" << result.milliseconds << "ms coup=(" << result.move.x << ","
              << result.move.y << ")"
              << " score=" << result.score << " PV_promotions=" << result.stats.rootPvPromotions
              << '\n';

    if (result.reachedDepth > 0) {
        Search fixed(result.reachedDepth);

        SearchResult reference = fixed.bestMove(game, 1);

        require(result.score == reference.score, "Score different a profondeur egale");

        std::cout << "PASS: score identique a P" << result.reachedDepth
                  << " (fixe=" << reference.score << ", progressif=" << result.score << ")\n";
    }

    std::cout << "PASS: coup legal\n";
}

int main() {
    try {
        Game game = buildPosition();

        testBudget(game, 25);
        testBudget(game, 120);
        testBudget(game, 450);

        std::cout << "ITERATIVE_DEPTH_TEST=PASS\n";
    } catch (const std::exception& error) {
        std::cerr << "FAIL: " << error.what() << '\n';
        return 1;
    }

    return 0;
}
