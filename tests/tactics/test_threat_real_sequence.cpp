#include "reference/ThreatSearchModels.hpp"

#include <iostream>

int main() {
    Game game;

    // Deux pierres blanches capturables uniquement
    // apres la creation de l'ancrage noir.
    game.setCell(10, 9, 2);
    game.setCell(11, 9, 2);

    // Geometrie de double-trois pour le coup
    // blanc de blocage en (12,9).
    game.setCell(12, 7, 2);
    game.setCell(12, 8, 2);
    game.setCell(10, 7, 2);
    game.setCell(11, 8, 2);

    game.captures[1] = 8;

    const Move first{9, 9};
    const Move finish{12, 9};

    // 1. Verifier qu'aucune victoire immediate
    // n'existe dans la position initiale.
    int immediateWins = 0;

    for (int y = 0; y < Game::SIZE; ++y) {
        for (int x = 0; x < Game::SIZE; ++x) {
            Game next = game;

            if (next.play({x, y}, 1) && next.winner == 1)
                ++immediateWins;
        }
    }

    // 2. Creer l'ancrage.
    Game afterFirst = game;
    bool firstLegal = afterFirst.play(first, 1);

    // 3. Tester le blocage blanc.
    Game afterBlock = afterFirst;
    bool blockLegal = firstLegal && afterBlock.play(finish, 2);

    // 4. Oracle independant :
    // parcourir toutes les reponses legales.
    int legalReplies = 0;
    int winningReplies = 0;
    int failures = 0;

    if (firstLegal && afterFirst.winner == 0) {
        for (int y = 0; y < Game::SIZE; ++y) {
            for (int x = 0; x < Game::SIZE; ++x) {
                Game reply = afterFirst;

                if (!reply.play({x, y}, 2))
                    continue;

                ++legalReplies;

                if (reply.winner != 0) {
                    ++failures;
                    std::cout << "DEFENSE TERMINALE " << x << "," << y << '\n';
                    continue;
                }

                Game next = reply;

                if (next.play(finish, 1) && next.winner == 1) {
                    ++winningReplies;
                } else {
                    ++failures;
                    if (failures <= 10)
                        std::cout << "DEFENSE EFFICACE " << x << "," << y << '\n';
                }
            }
        }
    }

    // 5. Comparer les deux algorithmes.
    auto old = ThreatSearch::verifyTwoTurnWin(game, 1, first, 20000);

    auto improved = ThreatSearch::verifyTwoTurnWin(
        game, 1, first, 20000, std::chrono::steady_clock::time_point::max(), false, true, true);

    std::cout << "===== SCENARIO SEQUENCE_REELLE =====\n"
              << "initial_immediate_wins=" << immediateWins << '\n'
              << "first_legal=" << firstLegal << '\n'
              << "after_first_winner=" << afterFirst.winner << '\n'
              << "white_block_legal=" << blockLegal << '\n'
              << "legal_replies=" << legalReplies << '\n'
              << "winning_replies=" << winningReplies << '\n'
              << "failures=" << failures << '\n';

    std::cout << "\n===== PREUVES =====\n"
              << "REFERENCE forced=" << old.forced << " exhausted=" << old.exhausted
              << " probes=" << old.probes << '\n'
              << "MODE_ETENDU forced=" << improved.forced << " exhausted=" << improved.exhausted
              << " probes=" << improved.probes << '\n';

    bool valid = immediateWins == 0 && firstLegal && afterFirst.winner == 0 && !blockLegal &&
                 legalReplies > 0 && failures == 0 && winningReplies == legalReplies;

    bool improvement = !old.forced && !old.exhausted && improved.forced && !improved.exhausted;

    std::cout << "\nSCENARIO_VALID=" << valid << "\nGAIN_TACTIQUE=" << improvement << '\n';

    return (valid && improvement) ? 0 : 1;
}
