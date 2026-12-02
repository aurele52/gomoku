#include "reference/ThreatChainReference.hpp"
#include "reference/ThreatSearchModels.hpp"

#include <chrono>
#include <cstdint>
#include <iostream>

using Clock = ThreatChain::Clock;

struct OracleResult {
    bool forced = false;
    int replies = 0;
    int covered = 0;
    int usedA = 0;
    int usedB = 0;
    Move counterexample{-1, -1};
    std::uint64_t simulations = 0;
};

// Creer une menace par capture dont la finition
// est protegee par le double-trois blanc.
static void addTrap(Game& g, int x, int y) {
    g.setCell(x + 1, y, 2);
    g.setCell(x + 2, y, 2);

    g.setCell(x + 3, y - 2, 2);
    g.setCell(x + 3, y - 1, 2);
    g.setCell(x + 1, y - 2, 2);
    g.setCell(x + 2, y - 1, 2);

    // Pierre noire permettant a ThreatChain de
    // considerer l'ancrage comme candidat proche.
    g.setCell(x - 1, y + 1, 1);
}

static Game position() {
    Game g;

    addTrap(g, 4, 4);
    addTrap(g, 13, 13);

    g.captures[1] = 8;

    return g;
}

// Verifier une strategie precise :
// Noir pose l'ancrage, puis joue la finition
// correspondante apres toute defense legale.
//
// Une reussite constitue une preuve independante.
// Un echec n'exclut PAS d'autres strategies gagnantes.
static bool anchorWorks(const Game& afterReply, Move anchor, Move finish, OracleResult& stats) {
    Game attack = afterReply;
    ++stats.simulations;

    if (!attack.play(anchor, 1))
        return false;

    if (attack.winner == 1)
        return true;

    if (attack.winner != 0)
        return false;

    int legalDefenses = 0;

    for (int y = 0; y < Game::SIZE; ++y) {
        for (int x = 0; x < Game::SIZE; ++x) {
            if (attack.board()[y][x] != 0)
                continue;

            Game defense = attack;
            ++stats.simulations;

            if (!defense.play({x, y}, 2))
                continue;

            ++legalDefenses;

            if (defense.winner == 1)
                continue;

            if (defense.winner != 0)
                return false;

            Game last = defense;
            ++stats.simulations;

            if (!last.play(finish, 1) || last.winner != 1)
                return false;
        }
    }

    return legalDefenses > 0;
}

static OracleResult oracleFive(const Game& game, Move first) {
    OracleResult result;

    Game afterFirst = game;
    ++result.simulations;

    if (!afterFirst.play(first, 1))
        return result;

    if (afterFirst.winner == 1) {
        result.forced = true;
        return result;
    }

    if (afterFirst.winner != 0)
        return result;

    const Move anchors[2] = {{4, 4}, {13, 13}};

    const Move finishes[2] = {{7, 4}, {16, 13}};

    for (int y = 0; y < Game::SIZE; ++y) {
        for (int x = 0; x < Game::SIZE; ++x) {
            if (afterFirst.board()[y][x] != 0)
                continue;

            Game reply = afterFirst;
            ++result.simulations;

            if (!reply.play({x, y}, 2))
                continue;

            ++result.replies;

            if (reply.winner == 1) {
                ++result.covered;
                continue;
            }

            if (reply.winner != 0) {
                result.counterexample = {x, y};
                return result;
            }

            bool covered = false;

            for (int i = 0; i < 2; ++i) {
                if (!anchorWorks(reply, anchors[i], finishes[i], result))
                    continue;

                covered = true;

                if (i == 0)
                    ++result.usedA;
                else
                    ++result.usedB;

                break;
            }

            if (!covered) {
                result.counterexample = {x, y};
                return result;
            }

            ++result.covered;
        }
    }

    result.forced = result.replies > 0;
    return result;
}

static void show(const char* name, const ThreatChain::Result& r, double milliseconds) {
    std::cout << name << " forced=" << r.forced << " exhausted=" << r.exhausted
              << " plies=" << r.winningPlies << " replies=" << r.legalReplies
              << " second=" << r.secondMoves << " verified=" << r.verifiedThreats
              << " probes=" << r.probes << " ms=" << milliseconds << '\n';
}

int main() {
    Game game = position();
    const Move first{9, 9};

    int immediateWins = 0;

    for (int y = 0; y < Game::SIZE; ++y) {
        for (int x = 0; x < Game::SIZE; ++x) {
            Game next = game;

            if (next.play({x, y}, 1) && next.winner == 1)
                ++immediateWins;
        }
    }

    std::cout << "===== CONDITIONS INITIALES =====\n"
              << "immediate_wins=" << immediateWins << '\n';

    const auto shortProof = ThreatSearch::verifyTwoTurnWin(
        game, 1, first, 30000, Clock::time_point::max(), false, true, true);

    std::cout << "SHORT forced=" << shortProof.forced << " exhausted=" << shortProof.exhausted
              << " probes=" << shortProof.probes << '\n';

    std::cout << "\n===== ORACLE INDEPENDANT =====\n";

    auto oracle = oracleFive(game, first);

    std::cout << "oracle_forced=" << oracle.forced << " replies=" << oracle.replies
              << " covered=" << oracle.covered << " used_A=" << oracle.usedA
              << " used_B=" << oracle.usedB << " simulations=" << oracle.simulations << " counter=("
              << oracle.counterexample.x << "," << oracle.counterexample.y << ")" << '\n';

    std::cout << "\n===== THREATCHAIN =====\n";

    auto run = [&](bool improved) {
        auto started = Clock::now();

        auto r = ThreatChain::verifyFivePlies(
            game, 1, first, 1200000, started + std::chrono::seconds(5), false, improved, improved);

        auto ms = std::chrono::duration<double, std::milli>(Clock::now() - started).count();

        show(improved ? "MODE_ETENDU" : "REFERENCE", r, ms);

        return r;
    };

    auto oldResult = run(false);
    auto newResult = run(true);

    bool scenarioValid =
        immediateWins == 0 && !shortProof.forced && !shortProof.exhausted && oracle.forced;

    bool improvement = scenarioValid && !oldResult.forced && newResult.forced &&
                       !newResult.exhausted && newResult.winningPlies == 5;

    std::cout << "\nSCENARIO_VALID=" << scenarioValid << "\nNEW_FIVE_PLY_PROOF=" << improvement
              << '\n';

    // Diagnostic exploratoire :
    // un scenario non concluant ne signifie pas
    // que l'algorithme est incorrect.
    if (!scenarioValid || !improvement)
        std::cout << "DIAGNOSTIC : scenario ou recherche "
                  << "a approfondir\n";
    else
        std::cout << "PREUVE_LONGUE : NOUVELLE PREUVE "
                  << "EN CINQ DEMI-COUPS\n";

    return 0;
}
