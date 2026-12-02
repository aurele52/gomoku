#include "game/Game.hpp"

#include <iostream>
#include <stdexcept>

void check(bool condition, const char* message) {
    if (!condition)
        throw std::runtime_error(message);
}

int main() {
    // Test 1 : double trois horizontal et vertical.
    Game cross;

    cross.setCell(8, 9, 1);
    cross.setCell(10, 9, 1);
    cross.setCell(9, 8, 1);
    cross.setCell(9, 10, 1);

    check(!cross.play({9, 9}, 1), "Double trois droit accepte");

    check(cross.board()[9][9] == 0 && cross.turns == 0, "Coup interdit mal annule");

    std::cout << "PASS: double trois droit\n";

    // Test 2 : une direction bloquee.
    Game blocked = cross;
    blocked.setCell(7, 9, 2);

    check(blocked.play({9, 9}, 1), "Trois bloque refuse");

    std::cout << "PASS: trois bloque\n";

    // Test 3 : double trois avec trou.
    Game broken;

    broken.setCell(8, 9, 1);
    broken.setCell(11, 9, 1);
    broken.setCell(9, 8, 1);
    broken.setCell(9, 10, 1);

    check(!broken.play({9, 9}, 1), "Double trois avec trou accepte");

    std::cout << "PASS: double trois avec trou\n";

    // Test 4 : deux diagonales.
    Game diagonals;

    diagonals.setCell(8, 8, 1);
    diagonals.setCell(10, 10, 1);
    diagonals.setCell(10, 8, 1);
    diagonals.setCell(8, 10, 1);

    check(!diagonals.play({9, 9}, 1), "Double trois diagonal accepte");

    std::cout << "PASS: double trois diagonal\n";

    // Test 5 : exception provisoire par capture.
    Game capturing;

    capturing.setCell(6, 9, 1);
    capturing.setCell(7, 9, 2);
    capturing.setCell(8, 9, 2);
    capturing.setCell(9, 8, 1);
    capturing.setCell(9, 10, 1);
    capturing.setCell(8, 8, 1);
    capturing.setCell(10, 10, 1);

    check(capturing.play({9, 9}, 1), "Capture avec double trois refusee");

    check(capturing.captures[1] == 2 && capturing.board()[9][7] == 0 &&
              capturing.board()[9][8] == 0,
          "Capture incorrecte");

    std::cout << "PASS: exception capture\n";

    // Test 6 : trois simple autorise.
    Game ordinary;

    ordinary.setCell(8, 9, 1);
    ordinary.setCell(10, 9, 1);

    check(ordinary.play({9, 9}, 1), "Trois simple refuse");

    std::cout << "PASS: trois simple\n";

    std::cout << "DOUBLE_THREE_TEST=PASS\n";
    return 0;
}
