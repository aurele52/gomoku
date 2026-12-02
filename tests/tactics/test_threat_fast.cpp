#include "game/Game.hpp"
#include "reference/ThreatSearchModels.hpp"

#include <iostream>
#include <stdexcept>

void require(bool ok, const char* message) {
    if (!ok)
        throw std::runtime_error(message);
}

Game openFour() {
    Game game;

    for (int x = 8; x <= 10; ++x)
        game.setCell(x, 9, 1);

    return game;
}

Game crossed(bool protectedFork) {
    Game game;

    for (int i = 6; i <= 8; ++i) {
        game.setCell(i, 9, 1);
        game.setCell(9, i, 1);
    }

    game.setCell(5, 9, 2);
    game.setCell(9, 5, 2);

    if (protectedFork) {
        game.setCell(10, 7, 2);
        game.setCell(7, 10, 2);
    }

    return game;
}

void compare(const char* name, Game game, Move move) {
    auto standard = ThreatSearch::verifyTwoTurnWin(game, 1, move, 4000);

    auto fast = ThreatSearch::verifyTwoTurnWin(game, 1, move, 4000,
                                               std::chrono::steady_clock::time_point::max(), true);

    require(!standard.exhausted && !fast.exhausted, "Budget insuffisant");

    require(standard.forced == fast.forced, "Resultat de preuve different");

    std::cout << "PASS: " << name << " forced=" << fast.forced << " probes=" << standard.probes
              << "->" << fast.probes << '\n';
}

int main() {
    try {
        compare("quatre ouvert", openFour(), {11, 9});
        compare("double menace", crossed(true), {9, 9});
        compare("capture defensive", crossed(false), {9, 9});

        Game counter = openFour();

        for (int y = 3; y <= 6; ++y)
            counter.setCell(3, y, 2);

        compare("contre-attaque", counter, {11, 9});

        Game captureWin;
        captureWin.captures[1] = 8;
        captureWin.setCell(10, 9, 2);
        captureWin.setCell(11, 9, 2);
        captureWin.setCell(12, 9, 1);

        require(ThreatSearch::potentialCaptureFinish(captureWin, {9, 9}, 1),
                "Capture gagnante eliminee par filtre");

        Game next = captureWin;

        require(next.play({9, 9}, 1) && next.winner == 1, "Capture gagnante invalide");

        std::cout << "PASS: capture gagnante preservee\n";
        std::cout << "RESULTAT: 5/5\n";
    } catch (const std::exception& e) {
        std::cerr << "FAIL: " << e.what() << '\n';
        return 1;
    }

    return 0;
}
