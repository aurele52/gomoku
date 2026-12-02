#include "game/Game.hpp"

#include <iostream>
#include <stdexcept>

void check(bool condition, const char* message) {
    if (!condition)
        throw std::runtime_error(message);
}

Game vulnerableFive() {
    Game game;

    // Quatre pierres horizontales.
    for (int x = 7; x <= 10; ++x)
        game.setCell(x, 9, 1);

    // Paire verticale vulnerable :
    // la pierre (9, 9) appartient aux cinq.
    game.setCell(9, 10, 1);
    game.setCell(9, 11, 2);

    return game;
}

void testSecureFive() {
    Game game;

    for (int x = 7; x <= 10; ++x)
        game.setCell(x, 9, 1);

    check(game.play({11, 9}, 1), "Placement refuse");

    check(game.winner == 1, "Cinq non cassable : victoire manquante");

    std::cout << "PASS: cinq non cassable\n";
}

void testVulnerableFive() {
    Game game = vulnerableFive();

    check(game.play({11, 9}, 1), "Placement refuse");

    check(game.winner == 0, "Victoire annoncee avant la capture possible");

    std::cout << "PASS: cinq cassable\n";
}

void testSuccessfulDefense() {
    Game game = vulnerableFive();

    game.play({11, 9}, 1);

    check(game.play({9, 8}, 2), "Capture de defense refusee");

    check(game.winner == 0, "La partie devrait continuer");

    check(game.board()[9][9] == 0 && game.board()[10][9] == 0 && game.captures[2] == 2,
          "Pierres capturees incorrectes");

    std::cout << "PASS: capture de defense\n";
}

void testMissedDefense() {
    Game game = vulnerableFive();

    game.play({11, 9}, 1);

    check(game.play({0, 0}, 2), "Coup adverse refuse");

    check(game.winner == 1, "Victoire apres defense manquee absente");

    std::cout << "PASS: defense manquee\n";
}

void testUnrelatedCapture() {
    Game game;

    for (int x = 7; x <= 10; ++x)
        game.setCell(x, 9, 1);

    // Capture possible, mais ailleurs.
    game.setCell(6, 4, 1);
    game.setCell(7, 4, 1);
    game.setCell(5, 4, 2);

    game.play({11, 9}, 1);

    check(game.winner == 1, "Capture sans rapport avec le cinq");

    std::cout << "PASS: capture non defensive\n";
}

void testTwoFives() {
    Game game = vulnerableFive();

    // Un deuxieme alignement de cinq,
    // vertical, termine par la meme pierre.
    for (int y : {7, 8, 10, 11})
        game.setCell(11, y, 1);

    game.play({11, 9}, 1);

    check(game.winner == 1, "Une capture ne casse pas les deux lignes");

    std::cout << "PASS: deux alignements de cinq\n";
}

void testCaptureVictory() {
    Game game = vulnerableFive();

    // Les blancs ont deja capture quatre paires.
    game.captures[2] = 8;

    game.play({11, 9}, 1);

    check(game.winner == 0, "Victoire noire prematuree");

    game.play({9, 8}, 2);

    check(game.winner == 2 && game.captures[2] == 10, "Victoire par dix captures non reconnue");

    std::cout << "PASS: victoire par capture\n";
}

void testUnrelatedWinningCapture() {
    Game game;

    for (int x = 7; x <= 10; ++x)
        game.setCell(x, 9, 1);

    // Capture gagnante possible loin du cinq.
    game.setCell(5, 4, 2);
    game.setCell(6, 4, 1);
    game.setCell(7, 4, 1);

    game.captures[2] = 8;

    check(game.play({11, 9}, 1), "Alignement refuse");

    check(game.winner == 0, "Victoire par cinq prematuree");

    Game missed = game;

    check(missed.play({0, 0}, 2), "Coup adverse refuse");

    check(missed.winner == 1, "Victoire apres capture manquee absente");

    check(game.play({8, 4}, 2), "Capture gagnante refusee");

    check(game.captures[2] == 10 && game.winner == 2, "Capture terminale non reconnue");

    for (int x = 7; x <= 11; ++x)
        check(game.cell(x, 9) == 1, "Le cinq devait rester intact");

    std::cout << "PASS: capture gagnante sans casser le cinq\n";
}

int main() {
    testSecureFive();
    testVulnerableFive();
    testSuccessfulDefense();
    testMissedDefense();
    testUnrelatedCapture();
    testTwoFives();
    testCaptureVictory();
    testUnrelatedWinningCapture();

    std::cout << "ENDGAME_CAPTURE_TEST=PASS\n";
    return 0;
}
