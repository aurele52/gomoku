#include "game/Game.hpp"
#include "reference/ThreatChainReference.hpp"
#include "reference/ThreatSearchModels.hpp"

#include <chrono>
#include <iostream>
#include <stdexcept>

void require(bool ok, const char* message) {
    if (!ok)
        throw std::runtime_error(message);
}

Game position() {
    Game game;

    // Deux menaces independantes.
    const int centers[2][2] = {{5, 5}, {13, 13}};

    for (const auto& center : centers) {
        int cx = center[0];
        int cy = center[1];

        for (int i = 1; i <= 3; ++i) {
            game.setCell(cx - i, cy, 1);
            game.setCell(cx, cy - i, 1);
        }

        game.setCell(cx - 4, cy, 2);
        game.setCell(cx, cy - 4, 2);
        game.setCell(cx - 2, cy + 1, 2);
        game.setCell(cx + 1, cy - 2, 2);
    }

    // O possede quatre pierres horizontales.
    // La gauche est bloquee par X.
    // O gagne immediatement en (18,3).
    game.setCell(13, 3, 1);

    for (int x = 14; x <= 17; ++x)
        game.setCell(x, 3, 2);

    return game;
}

void testUrgentDefense() {
    Game game = position();

    // Verifier la menace adverse elle-meme.
    Game losing = game;

    require(losing.play({0, 18}, 1), "Coup distant illegal");

    require(losing.play({18, 3}, 2), "Victoire adverse refusee");

    require(losing.winner == 2, "La menace adverse n'est pas gagnante");

    std::cout << "PASS: coup distant perd immediatement" << std::endl;
}

ThreatChain::Result checkMove(const Game& game, Move move, const char* name) {
    auto start = ThreatChain::Clock::now();

    auto result =
        ThreatChain::verifyFivePlies(game, 1, move, 1200000, start + std::chrono::seconds(6));

    double ms =
        std::chrono::duration<double, std::milli>(ThreatChain::Clock::now() - start).count();

    std::cout << name << " coup=(" << move.x << "," << move.y << ")"
              << " forced=" << result.forced << " exhausted=" << result.exhausted
              << " plies=" << result.winningPlies << " probes=" << result.probes
              << " replies=" << result.legalReplies << " time_ms=" << ms << std::endl;

    return result;
}

int main() {
    try {
        Game game = position();

        testUrgentDefense();

        auto bad = checkMove(game, {0, 18}, "COUP INUTILE");

        require(!bad.forced, "Fausse victoire apres coup inutile");

        require(!bad.exhausted, "Preuve du coup inutile incomplete");

        std::cout << "PASS: coup inutile correctement rejete" << std::endl;

        auto good = checkMove(game, {18, 3}, "DEFENSE OBLIGATOIRE");

        require(!good.exhausted, "Preuve defensive incomplete");

        require(good.forced, "Victoire forcee non trouvee apres defense");

        require(good.winningPlies == 5, "Longueur de preuve inattendue");

        std::cout << "PASS: defense suivie de victoire forcee" << std::endl;

        std::cout << "RESULTAT: 3/3\n";
    } catch (const std::exception& error) {
        std::cerr << "FAIL: " << error.what() << '\n';
        return 1;
    }

    return 0;
}
