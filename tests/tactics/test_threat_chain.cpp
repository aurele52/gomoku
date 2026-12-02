#include "game/Game.hpp"
#include "reference/ThreatChainReference.hpp"
#include "reference/ThreatSearchModels.hpp"

#include <chrono>
#include <iostream>
#include <stdexcept>

void require(bool condition, const char* message) {
    if (!condition)
        throw std::runtime_error(message);
}

Game twoIndependentForks() {
    Game game;

    // Deux croix independantes capables de
    // produire chacune deux quatre fermes.
    const int centers[2][2] = {{5, 5}, {13, 13}};

    for (const auto& center : centers) {
        const int cx = center[0];
        const int cy = center[1];

        for (int i = 1; i <= 3; ++i) {
            game.setCell(cx - i, cy, 1);
            game.setCell(cx, cy - i, 1);
        }

        game.setCell(cx - 4, cy, 2);
        game.setCell(cx, cy - 4, 2);

        // Bloquer la capture de la paire
        // diagonale commune aux alignements.
        game.setCell(cx - 2, cy + 1, 2);
        game.setCell(cx + 1, cy - 2, 2);
    }

    return game;
}

void show(const char* name, const ThreatChain::Result& result) {
    std::cout << name << " forced=" << result.forced << " exhausted=" << result.exhausted
              << " plies=" << result.winningPlies << " replies=" << result.legalReplies
              << " secondMoves=" << result.secondMoves << " threats=" << result.verifiedThreats
              << " probes=" << result.probes << std::endl;
}

void testFivePlyProof() {
    Game game = twoIndependentForks();

    // Premier coup volontairement eloigne :
    // il ne cree pas lui-meme de double quatre.
    Move first{9, 9};

    auto shortProof = ThreatSearch::verifyTwoTurnWin(game, 1, first, 4000);

    require(!shortProof.exhausted, "Preuve courte incomplete");

    require(!shortProof.forced, "Le premier coup gagne deja en trois plies");

    auto deadline = ThreatChain::Clock::now() + std::chrono::seconds(10);

    auto result = ThreatChain::verifyFivePlies(game, 1, first, 1200000, deadline);

    show("DOUBLE FOUR INDEPENDANT", result);

    require(!result.exhausted, "Budget epuise : preuve inconclusive");

    require(result.forced, "Victoire en cinq plies non prouvee");

    require(result.winningPlies == 5, "Longueur de preuve incorrecte");

    std::cout << "PASS: preuve en cinq demi-coups\n";
}

void testShorterWin() {
    Game game;

    for (int x = 8; x <= 10; ++x)
        game.setCell(x, 9, 1);

    auto result = ThreatChain::verifyFivePlies(game, 1, {11, 9}, 4000);

    show("QUATRE OUVERT", result);

    require(result.forced && result.winningPlies == 3 && !result.exhausted,
            "Victoire courte non reconnue");

    std::cout << "PASS: preuve courte preservee\n";
}

void testBudget() {
    Game game;

    for (int x = 8; x <= 10; ++x)
        game.setCell(x, 9, 1);

    auto result = ThreatChain::verifyFivePlies(game, 1, {11, 9}, 1);

    require(!result.forced && result.exhausted, "Budget insuffisant accepte");

    std::cout << "PASS: budget inconclusif\n";
}

int main() {
    try {
        testShorterWin();
        testBudget();
        testFivePlyProof();

        std::cout << "RESULTAT: 3/3\n";
    } catch (const std::exception& error) {
        std::cerr << "FAIL: " << error.what() << '\n';
        return 1;
    }

    return 0;
}
