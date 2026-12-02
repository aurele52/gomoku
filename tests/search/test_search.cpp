#include "game/Game.hpp"
#include "search/Search.hpp"

#include <iostream>
#include <iomanip>
#include <string>
#include <vector>

struct Scenario {
    std::string name;
    Game game;
    int player;
    int depth;
    Move expected;
    int expectedWinner;
    bool replayLoss = false;
};

bool sameMove(Move a, Move b) {
    return a.x == b.x && a.y == b.y;
}

Scenario alignmentWin() {
    Game game;

    for (int x = 7; x <= 10; ++x)
        game.setCell(x, 9, 1);

    game.setCell(6, 9, 2);

    return {"Victoire immediate par cinq", game, 1, 1, {11, 9}, 1};
}

Scenario captureWin() {
    Game game;

    game.captures[1] = 8;
    game.setCell(10, 9, 2);
    game.setCell(11, 9, 2);
    game.setCell(12, 9, 1);

    return {"Victoire immediate par capture", game, 1, 1, {9, 9}, 1};
}

Scenario mandatoryBlock() {
    Game game;

    game.setCell(6, 9, 1);

    for (int x = 7; x <= 10; ++x)
        game.setCell(x, 9, 2);

    return {"Blocage obligatoire du quatre", game, 1, 2, {11, 9}, 0};
}

Scenario defensiveCapture() {
    Game game;

    for (int x = 7; x <= 11; ++x)
        game.setCell(x, 9, 1);

    game.setCell(9, 10, 1);
    game.setCell(9, 11, 2);

    return {"Capture insuffisante contre cinq", game, 2, 2, {9, 8}, 0, true};
}

Scenario blockCaptureVictory() {
    Game game;

    game.captures[1] = 8;
    game.setCell(10, 9, 2);
    game.setCell(11, 9, 2);
    game.setCell(12, 9, 1);

    return {"Bloquer une capture gagnante adverse", game, 2, 2, {9, 9}, 0};
}

Scenario blockCaptureVictoryDepthOne() {
    Scenario scenario = blockCaptureVictory();
    scenario.name = "Defense capture gagnante P1";
    scenario.depth = 1;
    return scenario;
}

bool runScenario(const Scenario& scenario) {
    Search search(scenario.depth);
    SearchResult result = search.bestMove(scenario.game, scenario.player);

    Game next = scenario.game;
    bool legal = next.play(result.move, scenario.player);

    bool passed =
        legal && sameMove(result.move, scenario.expected) && next.winner == scenario.expectedWinner;

    if (scenario.replayLoss && legal) {
        Game reply = next;

        passed =
            passed && result.score <= -1000000000 && reply.play({9, 9}, 1) && reply.winner == 1;
    }

    std::cout << (passed ? "PASS" : "FAIL") << " | " << scenario.name << " | joue=("
              << result.move.x << "," << result.move.y << ") attendu=(" << scenario.expected.x
              << "," << scenario.expected.y << ")"
              << " | score=" << result.score << " | noeuds=" << result.stats.nodes
              << " | temps=" << std::fixed << std::setprecision(2) << result.milliseconds << "ms"
              << '\n';

    return passed;
}

int main() {
    std::vector<Scenario> scenarios = {alignmentWin(),        captureWin(),
                                       mandatoryBlock(),      defensiveCapture(),
                                       blockCaptureVictory(), blockCaptureVictoryDepthOne()};

    int passed = 0;

    for (const auto& scenario : scenarios) {
        if (runScenario(scenario))
            ++passed;
    }

    std::cout << "RESULTAT: " << passed << "/" << scenarios.size() << '\n';

    return passed == static_cast<int>(scenarios.size()) ? 0 : 1;
}
