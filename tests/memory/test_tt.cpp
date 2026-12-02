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
        require(game.play(moves[i], static_cast<int>(i % 2) + 1), "Ouverture invalide");
    }

    return game;
}

void compare(const Game& game, int player, int depth) {
    Search withoutTT(depth, false, false);
    Search withTT(depth, false, true);

    auto baseline = withoutTT.bestMove(game, player);
    auto cached = withTT.bestMove(game, player);

    Game next = game;

    require(next.play(cached.move, player), "Coup du cache illegal");

    require(baseline.score == cached.score, "Score different avec la table");

    require(cached.stats.ttProbes > 0, "Table non consultee");

    std::cout << "PASS P" << depth << " | score=" << cached.score
              << " | noeuds sans TT=" << baseline.stats.nodes << " | avec TT=" << cached.stats.nodes
              << " | hits=" << cached.stats.ttHits << " | cutoffs=" << cached.stats.ttCutoffs
              << " | stores=" << cached.stats.ttStores << '\n';
}

int main() {
    try {
        Game game = buildPosition();

        compare(game, 1, 3);
        compare(game, 1, 4);

        std::cout << "TOUS LES TESTS TT OK\n";
    } catch (const std::exception& error) {
        std::cerr << "FAIL: " << error.what() << '\n';
        return 1;
    }

    return 0;
}
