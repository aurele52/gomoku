#include "game/Game.hpp"
#include "reference/ThreatSearchModels.hpp"

#include <iostream>
#include <stdexcept>

int main() {
    Game game;
    game.captures[1] = 6;

    // Deux paires capturees par (9,9).
    game.setCell(10, 9, 2);
    game.setCell(11, 9, 2);
    game.setCell(12, 9, 1);

    game.setCell(9, 10, 2);
    game.setCell(9, 11, 2);
    game.setCell(9, 12, 1);

    Move finish{9, 9};

    if (!ThreatSearch::potentialCaptureFinish(game, finish, 1))
        throw std::runtime_error("Filtre a ignore la double capture gagnante");

    Game next = game;

    if (!next.play(finish, 1) || next.captures[1] != 10 || next.winner != 1)
        throw std::runtime_error("Victoire par double capture incorrecte");

    // Le filtre rapide doit conserver ce coup
    // dans la liste des victoires possibles.
    Game afterFirst = game;

    if (!afterFirst.play({0, 0}, 1))
        throw std::runtime_error("Premier coup invalide");

    bool foundByFullSearch = false;
    bool foundByFastFilter = false;

    for (int y = 0; y < Game::SIZE; ++y) {
        for (int x = 0; x < Game::SIZE; ++x) {
            if (afterFirst.board()[y][x] != 0)
                continue;

            Move move{x, y};
            Game candidate = afterFirst;

            bool wins = candidate.play(move, 1) && candidate.winner == 1;

            if (x != 9 || y != 9)
                continue;

            foundByFullSearch = wins;

            bool accepted = ThreatSearch::existingFive(afterFirst, 1) ||
                            ThreatSearch::potentialFiveFinish(afterFirst, move, 1) ||
                            ThreatSearch::potentialCaptureFinish(afterFirst, move, 1);

            foundByFastFilter = accepted && wins;
        }
    }

    if (!foundByFullSearch || !foundByFastFilter)
        throw std::runtime_error("Filtre rapide a perdu le coup gagnant");

    std::cout << "PASS: double capture depuis 6\n"
              << "PASS: victoire par 10 captures\n"
              << "PASS: filtre rapide conserve la victoire\n"
              << "RESULTAT: 3/3\n";
}
