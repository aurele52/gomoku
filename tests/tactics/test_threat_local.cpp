#include "reference/ThreatChainReference.hpp"

#include <iostream>

int main() {
    bool ok = true;

    // Capture gagnante inexistante avant
    // l'ajout de l'ancrage noir (9,9).
    Game before;
    before.setCell(10, 9, 2);
    before.setCell(11, 9, 2);
    before.captures[1] = 8;

    Game after = before;
    after.setCell(9, 9, 1);

    bool created = ThreatChain::hasNewLocalSingleFinish(before, after, {9, 9}, 1);

    // Ajouter une pierre sans relation avec
    // la capture deja disponible.
    Game unrelated = after;
    unrelated.setCell(0, 0, 1);

    bool inheritedGlobal = ThreatChain::hasPotentialSingleFinish(unrelated, 1);

    bool inheritedLocal = ThreatChain::hasNewLocalSingleFinish(after, unrelated, {0, 0}, 1);

    // Une capture reelle doit toujours pouvoir
    // franchir le filtre differentiel.
    Game captureBefore;
    captureBefore.setCell(10, 9, 2);
    captureBefore.setCell(11, 9, 2);
    captureBefore.setCell(12, 9, 1);
    captureBefore.captures[1] = 6;

    Game captureAfter = captureBefore;
    bool captureLegal = captureAfter.play({9, 9}, 1);

    bool captureRetained = captureLegal && ThreatChain::hasNewLocalSingleFinish(
                                               captureBefore, captureAfter, {9, 9}, 1);

    std::cout << "===== FILTRE FILTRE_LOCAL =====\n"
              << "NEW_CAPTURE_THREAT=" << created << '\n'
              << "INHERITED_GLOBAL=" << inheritedGlobal << '\n'
              << "INHERITED_LOCAL=" << inheritedLocal << '\n'
              << "CAPTURE_RETAINED=" << captureRetained << '\n';

    ok = created && inheritedGlobal && !inheritedLocal && captureRetained;

    std::cout << (ok ? "FILTRE_LOCAL PASS" : "FILTRE_LOCAL FAIL") << '\n';

    return ok ? 0 : 1;
}
