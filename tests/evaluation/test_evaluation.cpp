#include "evaluation/Evaluation.hpp"

#include <iostream>
#include <stdexcept>

void check(bool condition, const char* message) {
    if (!condition)
        throw std::runtime_error(message);
}

static void playObserved(Game& game, Evaluation::BehaviorHistory& history, Move move, int player) {
    const int previous = game.captures[player];

    check(game.play(move, player), "Illegal observed move");

    history.observe(game, move, player, previous);
}

static void testDynamicEvaluation() {
    using namespace Evaluation;

    BehaviorHistory emptyHistory;

    check(emptyHistory.profile().alignment[1] == 0 && emptyHistory.profile().capture[1] == 0,
          "Empty history must be neutral");

    std::cout << "DYNAMIC_NEUTRAL=PASS\n";

    // Same final board, different move order.
    Game first;
    Game second;

    BehaviorHistory firstHistory;
    BehaviorHistory secondHistory;

    const int orderA[] = {4, 5, 6, 7};
    const int orderB[] = {4, 6, 7, 5};

    for (int i = 0; i < 4; ++i) {
        playObserved(first, firstHistory, {orderA[i], 9}, 1);
        playObserved(first, firstHistory, {2 * i, 0}, 2);

        playObserved(second, secondHistory, {orderB[i], 9}, 1);
        playObserved(second, secondHistory, {2 * i, 0}, 2);
    }

    check(first.board() == second.board() && first.turns == second.turns &&
              first.captures == second.captures && first.winner == second.winner,
          "Expected identical positions");

    const auto a = firstHistory.profile();
    const auto b = secondHistory.profile();

    check(a.alignment[1] == 10, "Alignment profile missing");
    check(b.alignment[1] == 0, "Insufficient signals not neutral");

    std::cout << "DYNAMIC_ALIGNMENT_PROFILE=PASS\n";

    check(score(first, 1, a) > score(second, 1, b), "History does not influence evaluation");

    std::cout << "DYNAMIC_SAME_BOARD_DIFFERENT_HISTORY=PASS\n";

    check(score(first, 1) == score(first, 1, b), "Neutral profile changed static evaluation");

    check(score(first, 1, a) == -score(first, 2, a), "Dynamic Negamax symmetry failure");

    std::cout << "DYNAMIC_SYMMETRY=PASS\n";

    Incremental cache(first);

    check(cache.score(first, 1, a) == score(first, 1, a) &&
              cache.score(first, 2, a) == score(first, 2, a),
          "Dynamic incremental evaluation mismatch");

    std::cout << "DYNAMIC_INCREMENTAL=PASS\n";

    // Simulate a move without observing it.
    const int original = score(first, 1, a);

    UndoState undo;
    EvaluationUndoState cacheUndo;

    check(first.apply({12, 12}, 1, undo), "Simulation failed");

    cache.apply(first, undo.changes, 1, cacheUndo);

    check(cache.score(first, 1, a) == score(first, 1, a),
          "Dynamic evaluation mismatch after apply");

    cache.undo(cacheUndo);
    first.undo(undo);

    check(cache.score(first, 1, a) == original, "Dynamic cache restoration failure");

    check(firstHistory.stats(1).moves == 4, "Simulated move altered behavior history");

    std::cout << "DYNAMIC_APPLY_UNDO=PASS\n";

    // Two actual pair captures, no alignment signal.
    Game captureGame;
    BehaviorHistory captureHistory;

    const Move captureSequence[] = {{5, 4},  {6, 4}, {5, 12}, {7, 4}, {8, 4},
                                    {6, 12}, {0, 0}, {7, 12}, {8, 12}};

    int player = 1;

    for (Move move : captureSequence) {
        playObserved(captureGame, captureHistory, move, player);
        player = 3 - player;
    }

    check(captureGame.captures[1] == 4, "Expected two captures");
    check(captureHistory.stats(1).captureMoves == 2, "Capture behavior count incorrect");

    const auto captureProfile = captureHistory.profile();

    check(captureProfile.capture[1] == 10, "Capture profile missing");

    std::cout << "DYNAMIC_CAPTURE_PROFILE=PASS\n";

    Game opportunity;

    opportunity.setCell(4, 9, 1);
    opportunity.setCell(5, 9, 2);
    opportunity.setCell(6, 9, 2);

    check(score(opportunity, 1, captureProfile) > score(opportunity, 1),
          "Capture opportunity not adapted");

    Incremental captureCache(opportunity);

    check(captureCache.score(opportunity, 1, captureProfile) ==
              score(opportunity, 1, captureProfile),
          "Capture profile incremental mismatch");

    opportunity.captures[1] = 8;

    check(score(opportunity, 1, captureProfile) == score(opportunity, 1),
          "Critical capture weight was modified");

    std::cout << "DYNAMIC_CRITICAL_CAPTURE_PRESERVED=PASS\n";
    std::cout << "DYNAMIC_EVALUATION=PASS\n";
}

int main() {
    testDynamicEvaluation();
    Game empty;

    check(Evaluation::score(empty, 1) == 0, "Plateau vide non neutre");

    std::cout << "PASS: plateau vide\n";

    Game open;

    open.setCell(8, 9, 1);
    open.setCell(9, 9, 1);
    open.setCell(10, 9, 1);

    Game blocked = open;
    blocked.setCell(7, 9, 2);

    check(Evaluation::score(open, 1) > Evaluation::score(blocked, 1), "Trois ouvert mal evalue");

    std::cout << "PASS: trois ouvert mieux que bloque\n";

    check(Evaluation::score(open, 1) == -Evaluation::score(open, 2),
          "Scores des joueurs non symetriques");

    std::cout << "PASS: symetrie des scores\n";

    Game multiple = open;
    multiple.setCell(9, 8, 1);
    multiple.setCell(9, 10, 1);

    check(Evaluation::score(multiple, 1) > Evaluation::score(open, 1),
          "Menaces combinees mal evaluees");

    std::cout << "PASS: menaces combinees\n";

    Game captures;

    captures.setCell(4, 9, 1);
    captures.setCell(5, 9, 2);
    captures.setCell(6, 9, 2);
    captures.captures[1] = 8;

    Game earlier = captures;
    earlier.captures[1] = 6;

    check(Evaluation::score(captures, 1) > Evaluation::score(earlier, 1),
          "Capture gagnante mal ponderee");

    std::cout << "PASS: captures proches de la victoire\n";

    Game before = captures;

    (void)Evaluation::score(captures, 1);

    check(before.board() == captures.board() && before.captures == captures.captures &&
              before.turns == captures.turns && before.winner == captures.winner,
          "L'heuristique a modifie la position");

    std::cout << "PASS: aucune mutation du plateau\n";
    std::cout << "EVALUATION_TEST=PASS\n";
}
