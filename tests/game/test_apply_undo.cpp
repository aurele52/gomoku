#include "game/Game.hpp"
#include "game/ScopedMove.hpp"
#include "memory/Zobrist.hpp"
#include "evaluation/Evaluation.hpp"

#include <cstdlib>
#include <iostream>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

static unsigned long long comparisons = 0;

static void require(bool condition, const std::string& message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(1);
    }
}

static void compareMove(Game& game, Move move, int player) {
    const Game before = game;
    Game reference = game;

    const std::uint64_t parentHash = Zobrist::hash(before, player);

    MoveChanges expected{};
    UndoState state{};

    const bool referenceLegal = reference.play(move, player, &expected);

    const bool actualLegal = game.apply(move, player, state);

    require(referenceLegal == actualLegal, "legality mismatch");

    require(game.sameState(reference), "state mismatch after apply");

    require(state.changes.count == expected.count, "change count mismatch");

    require(state.active == actualLegal, "active flag mismatch");

    for (int i = 0; i < expected.count; ++i) {
        require(state.changes.cells[i].x == expected.cells[i].x &&
                    state.changes.cells[i].y == expected.cells[i].y,
                "changed cell mismatch");
    }

    if (actualLegal) {

        // Reconstruction complete depuis le plateau enfant.
        const Evaluation::Incremental rebuilt(game);

        // Cache de la position parent.
        const Evaluation::Incremental parentCache(before);

        // Methode de reference : lecture du plateau parent.
        auto referenceCache = parentCache;

        referenceCache.update(game, state.changes, &before);

        // Methode incrementale : transition legale sans parent.
        auto legalCache = parentCache;

        legalCache.update(game, state.changes, nullptr, player);

        // Methode generique avec decodage ternaire.
        auto decodedCache = parentCache;

        decodedCache.update(game, state.changes);

        require(referenceCache.sameState(rebuilt), "reference cache state mismatch");

        require(legalCache.sameState(rebuilt), "legal transition cache state mismatch");

        require(decodedCache.sameState(rebuilt), "decoded cache state mismatch");

        for (int side = 1; side <= 2; ++side) {
            const int expectedScore = Evaluation::score(game, side);

            require(legalCache.score(game, side) == expectedScore,
                    "legal transition score mismatch");

            require(referenceCache.score(game, side) == expectedScore,
                    "reference incremental score mismatch");
        }

        const std::uint64_t expectedHash = Zobrist::hash(reference, 3 - player);

        const std::uint64_t metadataHash = Zobrist::nextHash(
            parentHash, before.captures, before.winner, before.turns, game, state.changes, player);

        const std::uint64_t undoHash = Zobrist::nextHash(parentHash, game, state);

        require(metadataHash == expectedHash, "metadata Zobrist mismatch");

        require(undoHash == expectedHash, "UndoState Zobrist mismatch");
    } else {
        require(Zobrist::hash(game, player) == parentHash, "illegal move changed Zobrist hash");
    }

    game.undo(state);

    require(Zobrist::hash(game, player) == parentHash, "Zobrist mismatch after undo");

    require(game.sameState(before), "state mismatch after undo");

    require(!state.active, "undo still active");

    // Une seconde annulation ne doit rien modifier.
    game.undo(state);

    require(game.sameState(before), "inactive undo modified game");

    ++comparisons;
}

static void testBasic() {
    Game game;

    compareMove(game, {9, 9}, 1);
    compareMove(game, {9, 9}, 2);

    compareMove(game, {-1, 9}, 1);
    compareMove(game, {19, 9}, 2);
    compareMove(game, {9, -1}, 1);
    compareMove(game, {9, 19}, 2);

    compareMove(game, {9, 9}, 0);
    compareMove(game, {9, 9}, 3);

    game.setCell(9, 9, 1);
    compareMove(game, {9, 9}, 2);

    game.winner = 1;
    compareMove(game, {10, 9}, 2);

    std::cout << "PASS basic and illegal moves\n";
}

static void testCaptures() {
    const int directions[8][2] = {{1, 0}, {-1, 0},  {0, 1},  {0, -1},
                                  {1, 1}, {-1, -1}, {1, -1}, {-1, 1}};

    for (int player = 1; player <= 2; ++player) {
        for (const auto& d : directions) {
            Game game;

            const int dx = d[0];
            const int dy = d[1];

            game.setCell(9 + dx, 9 + dy, 3 - player);
            game.setCell(9 + 2 * dx, 9 + 2 * dy, 3 - player);
            game.setCell(9 + 3 * dx, 9 + 3 * dy, player);

            Game result = game;

            require(result.play({9, 9}, player), "capture rejected");

            require(result.captures[player] == 2, "expected two captures");

            compareMove(game, {9, 9}, player);
        }
    }

    std::cout << "PASS capture in eight directions\n";
}

static void testMaximumCapture() {
    for (int player = 1; player <= 2; ++player) {
        Game game;

        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                if (dx == 0 && dy == 0)
                    continue;

                game.setCell(9 + dx, 9 + dy, 3 - player);

                game.setCell(9 + 2 * dx, 9 + 2 * dy, 3 - player);

                game.setCell(9 + 3 * dx, 9 + 3 * dy, player);
            }
        }

        Game reference = game;

        MoveChanges changes{};

        require(reference.play({9, 9}, player, &changes), "maximum capture rejected");

        require(reference.captures[player] == 16, "expected sixteen captured stones");

        require(changes.count == 17, "expected 17 cells");
        require(reference.winner == player, "capture win");

        compareMove(game, {9, 9}, player);
    }

    std::cout << "PASS maximum simultaneous captures\n";
}

static void testDoubleThree() {
    Game game;

    game.setCell(8, 9, 1);
    game.setCell(10, 9, 1);
    game.setCell(9, 8, 1);
    game.setCell(9, 10, 1);

    Game reference = game;

    require(!reference.play({9, 9}, 1), "double three should be illegal");

    compareMove(game, {9, 9}, 1);

    std::cout << "PASS double three rollback\n";
}

static void testTerminal() {
    {
        Game game;

        for (int x = 5; x <= 8; ++x)
            game.setCell(x, 9, 1);

        Game reference = game;

        require(reference.play({9, 9}, 1), "winning five rejected");

        require(reference.winner == 1, "five win");

        compareMove(game, {9, 9}, 1);
    }

    {
        Game game;

        game.captures[2] = 8;
        game.setCell(10, 9, 1);
        game.setCell(11, 9, 1);
        game.setCell(12, 9, 2);

        Game reference = game;

        require(reference.play({9, 9}, 2), "capture victory rejected");

        require(reference.winner == 2, "capture victory");

        compareMove(game, {9, 9}, 2);
    }

    std::cout << "PASS terminal states\n";
}

static void testActiveState() {
    Game game;
    const Game initial = game;

    UndoState state{};

    require(game.apply({9, 9}, 1, state), "initial apply");

    const Game applied = game;
    bool rejected = false;

    try {
        game.apply({10, 9}, 2, state);
    } catch (const std::logic_error&) {
        rejected = true;
    }

    require(rejected, "active state reused");
    require(game.sameState(applied), "reuse modified game");

    game.undo(state);

    require(game.sameState(initial), "reuse rollback");

    std::cout << "PASS UndoState reuse protection\n";
}

static void testRandomGames() {
    std::mt19937 random(12001);

    constexpr int games = 32;
    constexpr int maxPlies = 180;

    for (int run = 0; run < games; ++run) {
        Game game;

        std::vector<Game> snapshots;
        std::vector<UndoState> states;

        snapshots.reserve(maxPlies);
        states.reserve(maxPlies);

        int player = 1;

        for (int ply = 0; ply < maxPlies && game.winner == 0; ++ply) {

            bool played = false;

            for (int attempt = 0; attempt < 500; ++attempt) {
                Move move{static_cast<int>(random() % 19), static_cast<int>(random() % 19)};

                compareMove(game, move, player);

                const Game before = game;

                UndoState state{};

                if (!game.apply(move, player, state))
                    continue;

                snapshots.push_back(before);
                states.push_back(state);

                player = 3 - player;
                played = true;
                break;
            }

            if (!played)
                break;
        }

        while (!states.empty()) {
            game.undo(states.back());

            require(game.sameState(snapshots.back()), "nested undo mismatch");

            states.pop_back();
            snapshots.pop_back();
        }

        require(game.sameState(Game{}), "initial state not restored");
    }

    std::cout << "PASS " << games << " random games with nested undo\n";
}

static void testBreakableFive() {
    Game game;

    for (int x = 5; x <= 8; ++x)
        game.setCell(x, 9, 1);

    game.setCell(7, 10, 1);
    game.setCell(7, 11, 2);

    const Game initial = game;

    compareMove(game, {9, 9}, 1);

    UndoState first{};

    require(game.apply({9, 9}, 1, first), "breakable five rejected");

    require(game.winner == 0, "breakable five incorrectly wins");

    const Game pending = game;

    // Blanc capture deux pierres noires
    // et casse l'alignement horizontal.
    compareMove(game, {7, 8}, 2);

    UndoState defense{};

    require(game.apply({7, 8}, 2, defense), "defensive capture rejected");

    require(game.captures[2] == 2, "defensive capture count");

    require(game.cell(7, 9) == 0 && game.cell(7, 10) == 0,
            "defensive capture did not remove stones");

    require(game.winner == 0, "defense did not save game");

    game.undo(defense);

    require(game.sameState(pending), "pending five restoration");

    // Une reponse legale qui ne casse pas le cinq
    // doit declencher la victoire du joueur noir.
    compareMove(game, {0, 0}, 2);

    Game missedDefense = game;

    require(missedDefense.play({0, 0}, 2), "missed defense rejected");

    require(missedDefense.winner == 1, "pending five should win");

    game.undo(first);

    require(game.sameState(initial), "breakable five rollback");

    std::cout << "PASS breakable five and defense\n";
}

static void testCaptureException() {
    Game game;

    game.setCell(8, 9, 1);
    game.setCell(10, 9, 1);
    game.setCell(9, 8, 1);
    game.setCell(9, 10, 1);

    Game withoutCapture = game;

    require(!withoutCapture.play({9, 9}, 1), "expected forbidden double three");

    // Ajout d'une capture diagonale.
    game.setCell(10, 10, 2);
    game.setCell(11, 11, 2);
    game.setCell(12, 12, 1);

    Game reference = game;

    require(reference.play({9, 9}, 1), "double three capture exception rejected");

    require(reference.captures[1] == 2, "capture exception count");

    compareMove(game, {9, 9}, 1);

    std::cout << "PASS double three capture exception\n";
}

static bool testEarlyReturn(Game& game) {
    ScopedMove move(game, {9, 9}, 1);

    if (!move)
        return false;

    return game.cell(9, 9) == 1;
}

static void testNestedException(Game& game, int depth) {
    if (depth == 4)
        throw std::runtime_error("simulated deadline");

    const Move moves[] = {{9, 9}, {10, 9}, {9, 10}, {10, 10}};

    ScopedMove move(game, moves[depth], 1 + depth % 2);

    require(static_cast<bool>(move), "nested scoped move rejected");

    testNestedException(game, depth + 1);
}

static void testScopedMove() {
    Game game;
    const Game initial = game;

    {
        ScopedMove move(game, {9, 9}, 1);

        require(static_cast<bool>(move), "scoped move rejected");

        require(move.changes().count == 1, "scoped change count");

        const Game parent = game;

        {
            ScopedMove child(game, {10, 9}, 2);

            require(static_cast<bool>(child), "scoped child rejected");
        }

        require(game.sameState(parent), "scoped child restoration");

        {
            ScopedMove illegal(game, {9, 9}, 2);

            require(!illegal, "occupied scoped move accepted");
        }

        require(game.sameState(parent), "illegal scoped move modified game");
    }

    require(game.sameState(initial), "normal scope restoration");

    require(testEarlyReturn(game), "early return test failed");

    require(game.sameState(initial), "early return restoration");

    bool caught = false;

    try {
        testNestedException(game, 0);
    } catch (const std::runtime_error&) {
        caught = true;
    }

    require(caught, "expected simulated deadline");

    require(game.sameState(initial), "exception restoration");

    // Exception apres une capture gagnante.
    game.captures[1] = 8;

    game.setCell(10, 9, 2);
    game.setCell(11, 9, 2);
    game.setCell(12, 9, 1);

    const Game beforeCapture = game;

    caught = false;

    try {
        ScopedMove capture(game, {9, 9}, 1);

        require(static_cast<bool>(capture), "scoped capture rejected");

        require(game.winner == 1, "scoped winning capture");

        throw std::runtime_error("capture interruption");
    } catch (const std::runtime_error&) {
        caught = true;
    }

    require(caught, "capture exception not caught");

    require(game.sameState(beforeCapture), "capture exception restoration");

    std::cout << "PASS scoped normal exit\n";
    std::cout << "PASS scoped illegal move\n";
    std::cout << "PASS scoped early return\n";
    std::cout << "PASS scoped nested exception\n";
    std::cout << "PASS scoped capture exception\n";
}

int main() {
    std::cout << "Game bytes: " << sizeof(Game) << '\n';

    std::cout << "UndoState bytes: " << sizeof(UndoState) << '\n';

    testBasic();
    testCaptures();
    testMaximumCapture();
    testDoubleThree();
    testTerminal();
    testActiveState();
    testBreakableFive();
    testCaptureException();
    testScopedMove();
    testRandomGames();

    std::cout << "Differential comparisons: " << comparisons << '\n';

    std::cout << "ZOBRIST APPLY/UNDO=PASS\n";
    std::cout << "INCREMENTAL CACHE STATE=PASS\n";
    std::cout << "ALL APPLY/UNDO TESTS PASSED\n";
}
