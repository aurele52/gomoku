#include "game/Game.hpp"

#include <iostream>
#include <stdexcept>

void check(bool condition, const char* message) {
    if (!condition)
        throw std::runtime_error(message);
}

void testDoubleThrees() {
    for (int kind = 0; kind < 3; ++kind) {
        Game game;

        game.setCell(9, 8, 1);
        game.setCell(9, 10, 1);

        if (kind == 0) {
            game.setCell(8, 9, 1);
            game.setCell(10, 9, 1);
        }
        if (kind == 1) {
            game.setCell(7, 9, 1);
            game.setCell(8, 9, 1);
        }
        if (kind == 2) {
            game.setCell(7, 9, 1);
            game.setCell(10, 9, 1);
        }

        Game before = game;

        check(!game.play({9, 9}, 1), "Double trois autorise");

        check(game.board() == before.board() && game.captures == before.captures &&
                  game.turns == before.turns,
              "Coup interdit mal annule");
    }

    std::cout << "PASS: trois formes de double trois\n";
}

void testFalseDoubleThree() {
    Game game;

    game.setCell(9, 8, 1);
    game.setCell(9, 10, 1);
    game.setCell(7, 9, 1);
    game.setCell(11, 9, 1);

    check(game.play({9, 9}, 1), "Faux double trois");

    Game blocked;

    blocked.setCell(9, 8, 1);
    blocked.setCell(9, 10, 1);
    blocked.setCell(8, 9, 1);
    blocked.setCell(10, 9, 1);
    blocked.setCell(7, 9, 2);

    check(blocked.play({9, 9}, 1), "Trois bloque incorrectement refuse");

    std::cout << "PASS: faux doubles trois\n";
}

void testCaptureException() {
    Game game;

    game.setCell(6, 9, 1);
    game.setCell(7, 9, 2);
    game.setCell(8, 9, 2);

    game.setCell(9, 8, 1);
    game.setCell(9, 10, 1);
    game.setCell(8, 8, 1);
    game.setCell(10, 10, 1);

    check(game.play({9, 9}, 1) && game.captures[1] == 2, "Exception de capture absente");

    std::cout << "PASS: exception capture\n";
}

void testCaptureWin() {
    Game game;

    game.captures[1] = 8;
    game.setCell(10, 9, 2);
    game.setCell(11, 9, 2);
    game.setCell(12, 9, 1);

    check(game.play({9, 9}, 1) && game.captures[1] == 10 && game.winner == 1,
          "Victoire par dix captures absente");

    std::cout << "PASS: dix captures\n";
}

void testPendingFive() {
    Game game;

    for (int x = 7; x <= 10; ++x)
        game.setCell(x, 9, 1);

    game.setCell(9, 10, 1);
    game.setCell(9, 11, 2);

    check(game.play({11, 9}, 1) && game.winner == 0, "Cinq cassable declare gagnant");

    Game defense = game;

    check(defense.play({9, 8}, 2) && defense.winner == 0 && defense.captures[2] == 2,
          "Defense par capture incorrecte");

    Game missed = game;

    check(missed.play({0, 0}, 2) && missed.winner == 1, "Defense manquee non sanctionnee");

    std::cout << "PASS: cinq cassable et defense\n";
}

void testMultipleFives() {
    Game game;

    for (int x = 7; x <= 10; ++x)
        game.setCell(x, 9, 1);

    game.setCell(9, 10, 1);
    game.setCell(9, 11, 2);

    for (int y : {7, 8, 10, 11})
        game.setCell(11, y, 1);

    check(game.play({11, 9}, 1) && game.winner == 1, "Deux lignes gagnantes mal gerees");

    std::cout << "PASS: plusieurs alignements\n";
}

void testOverline() {
    Game game;

    for (int x = 3; x < 8; ++x)
        game.setCell(x, 9, 1);

    check(game.play({8, 9}, 1) && game.winner == 1, "Six pierres non gagnantes");

    std::cout << "PASS: six pierres alignees\n";
}

int main() {
    try {
        testDoubleThrees();
        testFalseDoubleThree();
        testCaptureException();
        testCaptureWin();
        testPendingFive();
        testMultipleFives();
        testOverline();

        std::cout << "RULES_EDGE_CASES_TEST=PASS\n";
    } catch (const std::exception& e) {
        std::cerr << "FAIL: " << e.what() << '\n';
        return 1;
    }
}
