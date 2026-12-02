#include "reference/ThreatSearchModels.hpp"

#include <chrono>
#include <cstdint>
#include <iostream>

using Clock = std::chrono::steady_clock;

static ThreatSearch::Result verify(const Game& game, Move first, bool optimized,
                                   std::uint64_t budget = 10000) {
    return ThreatSearch::verifyTwoTurnWin(game, 1, first, budget, Clock::time_point::max(), false,
                                          true, optimized);
}

static void report(const char* name, const ThreatSearch::Result& r) {
    std::cout << name << " forced=" << r.forced << " exhausted=" << r.exhausted
              << " finishes=" << r.winningFinishes << " replies=" << r.legalReplies
              << " probes=" << r.probes << '\n';
}

static bool check(bool condition, const char* description) {
    std::cout << (condition ? "PASS: " : "FAIL: ") << description << '\n';

    return condition;
}

int main() {
    bool ok = true;

    // Scenario 1 : unique finition bloquable.
    Game blockable;

    blockable.setCell(4, 9, 2);

    for (int x = 5; x <= 7; ++x)
        blockable.setCell(x, 9, 1);

    auto oldBlock = verify(blockable, {8, 9}, false);

    auto newBlock = verify(blockable, {8, 9}, true);

    std::cout << "===== FINITION BLOQUABLE =====\n";
    report("REFERENCE", oldBlock);
    report("MODE_ETENDU", newBlock);

    ok &= check(!oldBlock.forced && !newBlock.forced && !oldBlock.exhausted && !newBlock.exhausted,
                "La menace bloquable reste non prouvee");

    ok &= check(newBlock.probes < oldBlock.probes, "Refutation moins couteuse");

    // Scenario 2 : unique finition interdite
    // au defenseur par double-trois.
    Game forced;

    forced.setCell(9, 9, 1);
    forced.setCell(10, 9, 2);
    forced.setCell(11, 9, 2);

    forced.setCell(12, 7, 2);
    forced.setCell(12, 8, 2);
    forced.setCell(10, 7, 2);
    forced.setCell(11, 8, 2);

    forced.captures[1] = 8;

    auto oldForced = verify(forced, {9, 8}, false);

    auto newForced = verify(forced, {9, 8}, true);

    std::cout << "\n===== FINITION NON BLOQUABLE =====\n";
    report("REFERENCE", oldForced);
    report("MODE_ETENDU", newForced);

    ok &=
        check(oldForced.forced && newForced.forced && !oldForced.exhausted && !newForced.exhausted,
              "Victoire forcee conservee");

    ok &= check(newForced.legalReplies == oldForced.legalReplies &&
                    newForced.probes == oldForced.probes + 1,
                "Une seule simulation supplementaire");

    // Scenario 3 : double menace classique.
    Game classic;

    for (int x = 8; x <= 10; ++x)
        classic.setCell(x, 9, 1);

    auto oldClassic = verify(classic, {11, 9}, false);

    auto newClassic = verify(classic, {11, 9}, true);

    std::cout << "\n===== DOUBLE MENACE =====\n";
    report("REFERENCE", oldClassic);
    report("MODE_ETENDU", newClassic);

    ok &= check(oldClassic.forced && newClassic.forced && oldClassic.probes == newClassic.probes &&
                    !oldClassic.exhausted && !newClassic.exhausted,
                "Double menace inchangee");

    // Scenario 4 : budget insuffisant.
    auto exhausted = verify(forced, {9, 8}, true, 2);

    ok &= check(exhausted.exhausted && !exhausted.forced, "Budget epuise reste inconclusif");

    std::cout << "\n" << (ok ? "MODE_ETENDU PASS" : "MODE_ETENDU FAIL") << '\n';

    return ok ? 0 : 1;
}
