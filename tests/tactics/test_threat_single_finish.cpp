#include "reference/ThreatSearchModels.hpp"

#include <chrono>
#include <iostream>

using Clock = std::chrono::steady_clock;

static bool check(bool value, const char* name) {
    std::cout << (value ? "PASS: " : "FAIL: ") << name << '\n';
    return value;
}

static ThreatSearch::Result verify(const Game& game, Move first, bool improved,
                                   std::uint64_t budget = 10000) {
    return ThreatSearch::verifyTwoTurnWin(game, 1, first, budget, Clock::time_point::max(), false,
                                          improved);
}

static void report(const char* name, const ThreatSearch::Result& r) {
    std::cout << name << " forced=" << r.forced << " exhausted=" << r.exhausted
              << " finishes=" << r.winningFinishes << " replies=" << r.legalReplies
              << " probes=" << r.probes << '\n';
}

int main() {
    bool ok = true;

    // Cas particulier : une seule case gagnante,
    // interdite au defenseur par double-trois.
    Game forced;
    forced.setCell(9, 9, 1);
    forced.setCell(10, 9, 2);
    forced.setCell(11, 9, 2);
    forced.setCell(12, 7, 2);
    forced.setCell(12, 8, 2);
    forced.setCell(10, 7, 2);
    forced.setCell(11, 8, 2);
    forced.captures[1] = 8;

    const Move first{9, 8};

    auto old = verify(forced, first, false);
    auto newer = verify(forced, first, true);
    auto original = ThreatSearch::verifyTwoTurnWin(forced, 1, first, 10000);

    std::cout << "\n===== UNIQUE FIN NON BLOQUABLE =====\n";
    report("REFERENCE     ", old);
    report("MODE_ETENDU  ", newer);

    ok &= check(!old.forced && !old.exhausted && !original.forced && !original.exhausted &&
                    old.probes == original.probes,
                "Comportement de reference preserve");

    ok &= check(newer.forced && !newer.exhausted && newer.winningFinishes == 1 &&
                    newer.legalReplies == 349,
                "Nouvelle victoire en trois demi-coups");

    // Cas negatif : quatre pierres noires,
    // avec une seule case de finition qui
    // peut etre occupee legalement par Blanc.
    Game blockable;
    blockable.setCell(4, 9, 2);

    for (int x = 5; x <= 7; ++x)
        blockable.setCell(x, 9, 1);

    Game afterFirst = blockable;
    bool firstLegal = afterFirst.play({8, 9}, 1);

    Game afterBlock = afterFirst;
    bool blockLegal = firstLegal && afterBlock.play({9, 9}, 2);

    auto negativeOld = verify(blockable, {8, 9}, false);

    auto negativeNew = verify(blockable, {8, 9}, true);

    std::cout << "\n===== UNIQUE FIN BLOQUABLE =====\n";
    report("REFERENCE     ", negativeOld);
    report("MODE_ETENDU  ", negativeNew);

    ok &= check(firstLegal && blockLegal && afterBlock.winner == 0, "Defense bloquante legale");

    ok &= check(!negativeNew.forced && !negativeNew.exhausted && negativeNew.winningFinishes == 1,
                "Aucune fausse victoire forcee");

    // Cas de reference : quatre ouvert,
    // deux fins gagnantes distinctes.
    Game doubleFinish;

    for (int x = 8; x <= 10; ++x)
        doubleFinish.setCell(x, 9, 1);

    auto classicOld = verify(doubleFinish, {11, 9}, false);

    auto classicNew = verify(doubleFinish, {11, 9}, true);

    std::cout << "\n===== DOUBLE MENACE =====\n";
    report("REFERENCE     ", classicOld);
    report("MODE_ETENDU  ", classicNew);

    ok &= check(classicOld.forced && classicNew.forced && !classicOld.exhausted &&
                    !classicNew.exhausted,
                "Preuve classique conservee");

    // Ne jamais transformer un budget epuise
    // en une preuve positive.
    auto exhausted = verify(forced, first, true, 2);

    ok &= check(exhausted.exhausted && !exhausted.forced, "Budget insuffisant reste inconclusif");

    std::cout << "\n" << (ok ? "MODE_ETENDU PASS" : "MODE_ETENDU FAIL") << '\n';

    return ok ? 0 : 1;
}
