#include "reference/ThreatChainReference.hpp"
#include "reference/ThreatSearchModels.hpp"

#include <chrono>
#include <iostream>

using Clock = ThreatChain::Clock;

static Game uniqueCapture() {
    Game g;

    g.setCell(10, 9, 2);
    g.setCell(11, 9, 2);

    g.setCell(12, 7, 2);
    g.setCell(12, 8, 2);
    g.setCell(10, 7, 2);
    g.setCell(11, 8, 2);

    g.captures[1] = 8;
    return g;
}

static Game blockableFive() {
    Game g;

    g.setCell(4, 9, 2);
    g.setCell(5, 9, 1);
    g.setCell(6, 9, 1);
    g.setCell(7, 9, 1);

    return g;
}

static Game multipleCapture() {
    Game g;
    g.captures[1] = 6;

    g.setCell(10, 9, 2);
    g.setCell(11, 9, 2);
    g.setCell(12, 9, 1);

    g.setCell(9, 10, 2);
    g.setCell(9, 11, 2);
    g.setCell(9, 12, 1);

    return g;
}

static void show(const char* label, const ThreatChain::Result& r) {
    std::cout << label << " forced=" << r.forced << " exhausted=" << r.exhausted
              << " plies=" << r.winningPlies << " probes=" << r.probes
              << " replies=" << r.legalReplies << " second=" << r.secondMoves
              << " verified=" << r.verifiedThreats << '\n';
}

int main() {
    bool ok = true;

    std::cout << "===== FINITION UNIQUE =====\n";

    Game unique = uniqueCapture();

    auto referenceShort = ThreatSearch::verifyTwoTurnWin(unique, 1, {9, 9}, 20000);

    auto improved = ThreatChain::verifyFivePlies(unique, 1, {9, 9}, 20000, Clock::time_point::max(),
                                                 false, true);

    std::cout << "reference_short_forced=" << referenceShort.forced << '\n';

    show("CHAINE_ETENDUE", improved);

    bool uniquePass = !referenceShort.forced && !referenceShort.exhausted && improved.forced &&
                      !improved.exhausted && improved.winningPlies == 3;

    std::cout << "UNIQUE_PASS=" << uniquePass << '\n';
    ok &= uniquePass;

    std::cout << "\n===== MENACE BLOQUABLE =====\n";

    Game blockable = blockableFive();

    auto blocked = ThreatChain::verifyFivePlies(
        blockable, 1, {8, 9}, 30000, Clock::now() + std::chrono::seconds(3), false, true);

    show("BLOCKED", blocked);

    // Exhausted signifie inconclusif :
    // ce n'est jamais une preuve positive.
    bool blockedPass = !blocked.forced;

    std::cout << "BLOCKED_PASS=" << blockedPass << '\n';

    ok &= blockedPass;

    std::cout << "\n===== CAPTURE MULTIPLE =====\n";

    Game multi = multipleCapture();

    const bool candidateDetected = ThreatChain::hasPotentialSingleFinish(multi, 1);

    Game captured = multi;

    bool actualWin = captured.play({9, 9}, 1) && captured.winner == 1;

    std::cout << "candidate_detected=" << candidateDetected << " actual_win=" << actualWin
              << " captures=" << captured.captures[1] << '\n';

    ok &= candidateDetected && actualWin;

    std::cout << "\n===== BUDGET =====\n";

    auto exhausted =
        ThreatChain::verifyFivePlies(unique, 1, {9, 9}, 1, Clock::time_point::max(), false, true);

    show("BUDGET_1", exhausted);

    bool budgetPass = !exhausted.forced && exhausted.exhausted;

    ok &= budgetPass;

    std::cout << "\nV9.4b " << (ok ? "PASS" : "FAIL") << '\n';

    return ok ? 0 : 1;
}
