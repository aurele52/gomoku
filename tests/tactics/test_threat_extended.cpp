#include "reference/ThreatChainReference.hpp"

#include <chrono>
#include <iostream>

static bool require(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        return false;
    }
    std::cout << "PASS: " << message << '\n';
    return true;
}

int main() {
    bool ok = true;

    Game game;
    game.setCell(9, 9, 1);
    game.setCell(10, 9, 2);
    game.setCell(11, 9, 2);

    const Move capture{12, 9};

    const bool oldFilter = ThreatChain::attackCandidateProximity(game, capture, 1, false);

    const bool newFilter = ThreatChain::attackCandidateProximity(game, capture, 1, true);

    Game after = game;
    const bool legal = after.play(capture, 1);

    ok &= require(!oldFilter, "REFERENCE rejette la capture distante");

    ok &= require(newFilter, "CAPTURE_DISTANTE accepte la capture distante");

    ok &= require(legal && after.captures[1] == 2, "Capture distante legalement valide");

    const Move nearby{9, 8};

    ok &= require(ThreatChain::attackCandidateProximity(game, nearby, 1, false) &&
                      ThreatChain::attackCandidateProximity(game, nearby, 1, true),
                  "Les coups adjacents restent acceptes");

    const Move irrelevant{18, 18};

    ok &= require(!ThreatChain::attackCandidateProximity(game, irrelevant, 1, false) &&
                      !ThreatChain::attackCandidateProximity(game, irrelevant, 1, true),
                  "Les coups distants ordinaires restent rejetes");

    // Verification de compatibilite sur une victoire
    // immediate. Ce test ne valide pas encore une
    // chaine gagnante de cinq demi-coups.
    Game winning;
    for (int x = 5; x <= 8; ++x)
        winning.setCell(x, 9, 1);

    auto deadline = ThreatChain::Clock::now() + std::chrono::seconds(2);

    auto oldProof = ThreatChain::verifyFivePlies(winning, 1, {9, 9}, 2000, deadline, false);

    auto newProof = ThreatChain::verifyFivePlies(winning, 1, {9, 9}, 2000, deadline, true);

    ok &=
        require(oldProof.forced && newProof.forced && !oldProof.exhausted && !newProof.exhausted &&
                    oldProof.winningPlies == 1 && newProof.winningPlies == 1,
                "Les deux modes prouvent la victoire immediate");

    std::cout << "OLD_PROBES=" << oldProof.probes << " NEW_PROBES=" << newProof.probes << '\n';

    std::cout << (ok ? "CAPTURE_DISTANTE PASS" : "CAPTURE_DISTANTE FAIL") << '\n';

    return ok ? 0 : 1;
}
