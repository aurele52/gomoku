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

Game crossedThreats() {
    Game game;

    for (int i = 6; i <= 8; ++i) {
        game.setCell(i, 9, 1);
        game.setCell(9, i, 1);
    }

    // Fermeture des deux extremites gauches/hautes.
    game.setCell(5, 9, 2);
    game.setCell(9, 5, 2);

    // les deux extremites de la diagonale
    // sont deja occupees par O.
    // Aucune capture passive n'est autorisee.
    game.setCell(10, 7, 2);
    game.setCell(7, 10, 2);

    return game;
}

void testCrossedFours() {
    Game game = crossedThreats();
    Game after = game;

    require(after.play({9, 9}, 1), "Coup central illegal");

    require(!ThreatFiltersReference::openFourThroughMove(after, {9, 9}, 1),
            "Le scenario comporte un quatre ouvert");

    require(ThreatSearch::hasTwoPotentialFiveFinishes(after, {9, 9}, 1),
            "Deux fins potentielles non detectees");

    auto proof = ThreatSearch::verifyTwoTurnWin(game, 1, {9, 9}, 4000);

    require(!proof.exhausted, "Preuve incomplete");
    require(proof.forced, "Double menace non prouvee");

    Search ai(1);
    auto result = ai.bestMove(game, 1);

    require(result.move.x == 9 && result.move.y == 9, "Mauvais coup choisi");

    require(result.stats.rootForcedWins == 1, "Preuve tactique non utilisee");

    std::cout << "PASS: deux quatre fermes croises"
              << " coup=(9,9)"
              << " score=" << result.score << " probes=" << result.stats.rootThreatProbes
              << " temps=" << result.milliseconds << "ms\n";
}

void testSingleThreat() {
    Game game = crossedThreats();

    // Retirer une pierre de la branche verticale :
    // il ne reste plus qu'un quatre ferme.
    game.setCell(9, 6, 0);

    Game after = game;

    require(after.play({9, 9}, 1), "Coup central refuse");

    require(!ThreatSearch::hasTwoPotentialFiveFinishes(after, {9, 9}, 1), "Fausse double menace");

    auto proof = ThreatSearch::verifyTwoTurnWin(game, 1, {9, 9}, 4000);

    require(!proof.forced && !proof.exhausted, "Fausse preuve de victoire");

    std::cout << "PASS: menace unique rejetee\n";
}

void testCounterattack() {
    Game game = crossedThreats();

    for (int y = 3; y <= 6; ++y)
        game.setCell(3, y, 2);

    auto proof = ThreatSearch::verifyTwoTurnWin(game, 1, {9, 9}, 4000);

    require(!proof.forced && !proof.exhausted, "Victoire adverse immediate ignoree");

    std::cout << "PASS: contre-attaque gagnante\n";
}

void testCapturableFork() {
    Game game = crossedThreats();

    // Retrouver la position initiale, dans laquelle
    // O peut preparer une capture diagonale.
    game.setCell(10, 7, 0);
    game.setCell(7, 10, 0);

    Game first = game;

    require(first.play({9, 9}, 1), "Premier coup de la menace refuse");

    require(ThreatSearch::hasTwoPotentialFiveFinishes(first, {9, 9}, 1),
            "Deux fins geometriques absentes");

    auto proof = ThreatSearch::verifyTwoTurnWin(game, 1, {9, 9}, 4000);

    require(!proof.forced && !proof.exhausted, "Double menace cassable declaree gagnante");

    Game reply = first;

    require(reply.play({10, 7}, 2), "Defense O refusee");

    require(reply.play({10, 9}, 1), "Fin X refusee");

    require(reply.winner == 0, "Cinq cassable declare gagnant");

    require(reply.play({7, 10}, 2), "Capture diagonale refusee");

    require(reply.captures[2] == 2 && reply.board()[9][8] == 0 && reply.board()[8][9] == 0,
            "Capture diagonale incorrecte");

    std::cout << "PASS: double menace refutee par capture\n";
}

void testDoubleThreeForbidden() {
    Game game;

    game.setCell(8, 9, 1);
    game.setCell(10, 9, 1);
    game.setCell(9, 8, 1);
    game.setCell(9, 10, 1);

    // Le centre creerait deux trois libres
    // simultanement, sans effectuer de capture.
    Game attempted = game;

    require(!attempted.play({9, 9}, 1), "Double-trois illegal accepte");

    auto proof = ThreatSearch::verifyTwoTurnWin(game, 1, {9, 9}, 4000);

    require(!proof.forced && !proof.exhausted, "Coup double-trois declare gagnant");

    std::cout << "PASS: interdiction double-trois respectee\n";
}

int main() {
    try {
        testCrossedFours();
        testSingleThreat();
        testCounterattack();
        testCapturableFork();
        testDoubleThreeForbidden();

        std::cout << "RESULTAT: 5/5\n";
    } catch (const std::exception& error) {
        std::cerr << "FAIL: " << error.what() << '\n';
        return 1;
    }

    return 0;
}
