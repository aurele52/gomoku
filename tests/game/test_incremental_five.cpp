#include "game/Game.hpp"

#include <iostream>
#include <stdexcept>

namespace {

void require(bool condition, const char* message) {
    if (!condition)
        throw std::runtime_error(message);
}

void testLocalFive() {
    constexpr int dirs[4][2] = {{1, 0}, {0, 1}, {1, 1}, {1, -1}};

    for (int player : {1, 2}) {
        for (const auto& dir : dirs) {
            for (int gap = 0; gap < 5; ++gap) {
                Game game;

                for (int i = 0; i < 5; ++i) {
                    if (i == gap)
                        continue;

                    game.setCell(9 + (i - 2) * dir[0], 9 + (i - 2) * dir[1], player);
                }

                require(game.play({0, 0}, 3 - player), "Cache initialization rejected");

                require(game.play({9 + (gap - 2) * dir[0], 9 + (gap - 2) * dir[1]}, player),
                        "Winning move rejected");

                require(game.winner == player, "Local five not detected");
            }
        }
    }

    std::cout << "PASS: local five in all directions\n";
}

void testPendingFive() {
    Game game;

    for (int x = 7; x <= 10; ++x)
        game.setCell(x, 9, 1);

    game.setCell(9, 10, 1);
    game.setCell(9, 11, 2);

    require(game.play({11, 9}, 1) && game.winner == 0, "Breakable five rejected");

    Game defense = game;
    Game missed = game;

    require(defense.play({9, 8}, 2) && defense.winner == 0 && defense.captures[2] == 2,
            "Defensive capture failed");

    require(missed.play({0, 0}, 2) && missed.winner == 1, "Surviving five missed");

    require(game.winner == 0 && game.board()[9][9] == 1, "Parent modified by child");

    std::cout << "PASS: pending five and copies\n";
}

void testRawInvalidation() {
    Game game;

    require(game.play({0, 0}, 1), "Initial move rejected");

    for (int x = 5; x < 10; ++x)
        game.setCell(x, 9, 1);

    require(game.play({18, 18}, 2) && game.winner == 1, "Raw insertion not detected");

    Game removed;

    for (int x = 7; x <= 10; ++x)
        removed.setCell(x, 9, 1);

    removed.setCell(9, 10, 1);
    removed.setCell(9, 11, 2);

    require(removed.play({11, 9}, 1) && removed.winner == 0, "Pending five initialization failed");

    removed.setCell(9, 9, 0);

    require(removed.play({0, 0}, 2) && removed.winner == 0, "Stale five survived raw removal");

    std::cout << "PASS: raw insertion and removal\n";
}

void testRollback() {
    Game game;

    game.setCell(8, 9, 1);
    game.setCell(10, 9, 1);
    game.setCell(9, 8, 1);
    game.setCell(9, 10, 1);

    require(game.play({0, 0}, 2), "Cache initialization rejected");

    const Game before = game;

    MoveChanges changes{};

    require(!game.play({9, 9}, 1, &changes), "Double-three accepted");

    require(game.board() == before.board() && game.blackRows() == before.blackRows() &&
                game.whiteRows() == before.whiteRows() && game.captures == before.captures &&
                game.turns == before.turns && game.winner == before.winner && changes.count == 0,
            "Invalid move changed state");

    require(game.play({18, 18}, 1) && game.winner == 0, "Move after rollback failed");

    std::cout << "PASS: rollback and subsequent move\n";
}

} // namespace

int main() {
    try {
        testLocalFive();
        testPendingFive();
        testRawInvalidation();
        testRollback();

        std::cout << "INCREMENTAL_FIVE_TESTS=PASS\n";

        return 0;
    } catch (const std::exception& e) {
        std::cerr << "FAIL: " << e.what() << '\n';
        return 1;
    }
}
