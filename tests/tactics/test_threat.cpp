#include "game/Game.hpp"
#include "reference/ThreatSearchModels.hpp"

#include <iostream>
#include <stdexcept>
#include <string>

void require(bool condition, const std::string& msg) {
    if (!condition)
        throw std::runtime_error(msg);
}

Game threeInRow() {
    Game game;

    game.setCell(8, 9, 1);
    game.setCell(9, 9, 1);
    game.setCell(10, 9, 1);

    return game;
}

void show(const char* name, const ThreatSearch::Result& result) {
    std::cout << "PASS: " << name << " forced=" << result.forced
              << " exhausted=" << result.exhausted << " finishes=" << result.winningFinishes
              << " replies=" << result.legalReplies << " probes=" << result.probes << '\n';
}

int main() {
    try {
        // 1. Quatre ouvert : deux possibilites
        // de faire cinq apres la reponse adverse.
        Game fork = threeInRow();

        auto a = ThreatSearch::verifyTwoTurnWin(fork, 1, {11, 9}, 4000);

        require(!a.exhausted, "Budget epuise pour le quatre ouvert");
        require(a.forced, "Quatre ouvert non reconnu");
        require(a.winningFinishes >= 2, "Fins gagnantes manquantes");

        show("quatre ouvert gagnant", a);

        // 2. Deux pierres ne suffisent pas pour
        // garantir une victoire au tour suivant.
        Game insufficient;
        insufficient.setCell(9, 9, 1);
        insufficient.setCell(10, 9, 1);

        auto b = ThreatSearch::verifyTwoTurnWin(insufficient, 1, {11, 9}, 4000);

        require(!b.forced && !b.exhausted, "Fausse victoire avec trois pierres");

        show("menace insuffisante", b);

        // 3. La capture verticale casse le quatre.
        //
        // X : (10,8) et (10,9)
        // O : (10,10)
        // O joue (10,7), capture les deux X.
        Game capturable = threeInRow();
        capturable.setCell(10, 8, 1);
        capturable.setCell(10, 10, 2);

        auto c = ThreatSearch::verifyTwoTurnWin(capturable, 1, {11, 9}, 4000);

        require(!c.forced && !c.exhausted, "Capture defensive ignoree");

        show("capture defensive", c);

        // 4. Une victoire adverse immediate
        // doit invalider la combinaison.
        Game opponentWin = threeInRow();

        for (int y = 3; y <= 6; ++y)
            opponentWin.setCell(3, y, 2);

        auto d = ThreatSearch::verifyTwoTurnWin(opponentWin, 1, {11, 9}, 4000);

        require(!d.forced && !d.exhausted, "Victoire adverse ignoree");

        show("contre-attaque gagnante", d);

        // 5. Un budget insuffisant ne doit
        // jamais produire une fausse preuve.
        auto e = ThreatSearch::verifyTwoTurnWin(fork, 1, {11, 9}, 1);

        require(!e.forced && e.exhausted, "Budget insuffisant mal gere");

        show("budget limite", e);

        std::cout << "RESULTAT: 5/5\n";
    } catch (const std::exception& error) {
        std::cerr << "FAIL: " << error.what() << '\n';
        return 1;
    }

    return 0;
}
