#include "reference/ThreatChainReference.hpp"

#include <chrono>
#include <iostream>

using Clock = ThreatChain::Clock;

struct Run {
    ThreatChain::Result result;
    double milliseconds = 0.0;
};

static Run verify(const Game& game, bool improved) {
    const auto start = Clock::now();

    Run run;
    run.result = ThreatChain::verifyFivePlies(game, 1, {9, 8}, 200000,
                                              start + std::chrono::seconds(3), improved);

    run.milliseconds = std::chrono::duration<double, std::milli>(Clock::now() - start).count();

    return run;
}

static void printResult(const char* name, const Run& run) {
    const auto& r = run.result;

    std::cout << name << " forced=" << r.forced << " exhausted=" << r.exhausted
              << " plies=" << r.winningPlies << " probes=" << r.probes
              << " replies=" << r.legalReplies << " second=" << r.secondMoves
              << " verified=" << r.verifiedThreats << " rejected=" << r.prefilterRejected
              << " ms=" << run.milliseconds << '\n';
}

int main() {
    Game game;

    // Noirs : ancrage de la capture.
    game.setCell(9, 9, 1);

    // Blancs : paire capturable.
    game.setCell(10, 9, 2);
    game.setCell(11, 9, 2);

    // Blancs : deux trois ouverts potentiels
    // qui rendraient la pose en (12,9) illegale.
    game.setCell(12, 7, 2);
    game.setCell(12, 8, 2);

    game.setCell(10, 7, 2);
    game.setCell(11, 8, 2);

    game.captures[1] = 8;

    Game afterFirst = game;

    const bool firstLegal = afterFirst.play({9, 8}, 1);

    Game blocked = afterFirst;
    const bool blockLegal = firstLegal && blocked.play({12, 9}, 2);

    Game afterReply = afterFirst;
    const bool replyLegal = firstLegal && afterReply.play({0, 0}, 2);

    Game afterCapture = afterReply;
    const bool captureLegal = replyLegal && afterCapture.play({12, 9}, 1);

    std::cout << "===== LEGALITE =====\n"
              << "first=" << firstLegal << " white_block=" << blockLegal
              << " other_reply=" << replyLegal << " black_capture=" << captureLegal
              << " captures=" << afterCapture.captures[1] << " winner=" << afterCapture.winner
              << '\n';

    if (!firstLegal || blockLegal || !replyLegal || !captureLegal || afterCapture.winner != 1) {
        std::cout << "SCENARIO NON VALIDE : "
                  << "examiner les regles avant comparaison\n";
        return 2;
    }

    std::cout << "\n===== PREUVES =====\n";

    Run old = verify(game, false);
    Run newer = verify(game, true);

    printResult("REFERENCE   ", old);
    printResult("CAPTURE_DISTANTE", newer);

    if (old.result.exhausted || newer.result.exhausted) {
        std::cout << "INCONCLUSIF : budget de preuve epuise\n";
        return 3;
    }

    if (!old.result.forced && newer.result.forced) {
        std::cout << "GAIN : nouvelle victoire forcee prouvee\n";
        return 0;
    }

    std::cout << "AUCUN GAIN PROUVE : "
              << "analyser les continuations\n";

    return 1;
}
