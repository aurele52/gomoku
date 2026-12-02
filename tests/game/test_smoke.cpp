#include "game/Game.hpp"

#include <iostream>
#include <stdexcept>

int main() {
    Game lines;

    for (int x = 0; x < 5; ++x) {
        if (!lines.play({x, 4}, 1)) {
            throw std::runtime_error("Test alignement: coup refuse");
        }
    }

    if (lines.winner != 1) {
        throw std::runtime_error("Test alignement echoue");
    }

    Game captures;

    captures.play({3, 3}, 1);
    captures.play({4, 3}, 2);
    captures.play({5, 3}, 2);
    captures.play({6, 3}, 1);

    if (captures.captures[1] != 2 || captures.cell(4, 3) != 0 || captures.cell(5, 3) != 0) {
        throw std::runtime_error("Test capture echoue");
    }

    if (captures.play({3, 3}, 2) || captures.play({-1, 0}, 1)) {
        throw std::runtime_error("Test coup invalide echoue");
    }

    std::cout << "SELF-TEST OK : alignement, capture "
              << "et coups invalides\n";
}
