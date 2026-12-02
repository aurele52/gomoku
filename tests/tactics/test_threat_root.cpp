#include "reference/ThreatFiltersReference.hpp"
#include "game/Game.hpp"
#include "search/Search.hpp"
#include "reference/ThreatSearchModels.hpp"

#include <iostream>
#include <stdexcept>

void require(bool condition, const char* message) {
    if (!condition)
        throw std::runtime_error(message);
}

Game threeInRow() {
    Game game;

    for (int x = 8; x <= 10; ++x)
        game.setCell(x, 9, 1);

    return game;
}

void testForcedAtDepthOne() {
    Game game = threeInRow();

    Search search(1);
    auto result = search.bestMove(game, 1);

    Game next = game;
    require(next.play(result.move, 1), "Coup P1 illegal");

    require(result.stats.rootForcedWins == 1, "Victoire forcee non detectee a P1");

    require(result.score >= 999999990, "Victoire forcee non valorisee");

    auto proof = ThreatSearch::verifyTwoTurnWin(game, 1, result.move, 4000);

    require(proof.forced, "Coup selectionne non prouve gagnant");

    std::cout << "PASS: victoire forcee P1"
              << " coup=(" << result.move.x << "," << result.move.y << ")"
              << " score=" << result.score << " probes=" << result.stats.rootThreatProbes
              << " temps=" << result.milliseconds << "ms\n";
}

void testRealDefensiveCapture() {
    Game game = threeInRow();

    game.setCell(10, 8, 1);
    game.setCell(10, 10, 2);

    Game afterFirst = game;

    require(afterFirst.play({11, 9}, 1), "Premier coup refuse");

    require(ThreatFiltersReference::openFourThroughMove(afterFirst, {11, 9}, 1),
            "Quatre ouvert non reconnu");

    Game afterCapture = afterFirst;

    require(afterCapture.play({10, 7}, 2), "Capture defensive refusee");

    require(afterCapture.captures[2] == 2, "Paire non capturee");

    require(afterCapture.board()[8][10] == 0 && afterCapture.board()[9][10] == 0,
            "Pierres capturees encore presentes");

    auto result = ThreatSearch::verifyTwoTurnWin(game, 1, {11, 9}, 4000);

    require(!result.forced && !result.exhausted, "Fausse victoire malgre la capture");

    std::cout << "PASS: capture defensive reelle"
              << " captures=" << afterCapture.captures[2] << " forced=" << result.forced << '\n';
}

void testOpponentCounterattack() {
    Game game = threeInRow();

    for (int y = 3; y <= 6; ++y)
        game.setCell(3, y, 2);

    auto result = ThreatSearch::verifyTwoTurnWin(game, 1, {11, 9}, 4000);

    require(!result.forced && !result.exhausted, "Contre-attaque ignoree");

    Search search(1);
    auto choice = search.bestMove(game, 1);

    require(choice.stats.rootForcedWins == 0, "Le moteur a declare une fausse victoire");

    std::cout << "PASS: contre-attaque adverse"
              << " forced=" << result.forced << '\n';
}

int main() {
    try {
        testForcedAtDepthOne();
        testRealDefensiveCapture();
        testOpponentCounterattack();

        std::cout << "RESULTAT: 3/3\n";
    } catch (const std::exception& error) {
        std::cerr << "FAIL: " << error.what() << '\n';
        return 1;
    }

    return 0;
}
