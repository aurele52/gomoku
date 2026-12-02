#include "game/Game.hpp"

#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <random>

namespace {

int checks = 0;
int legalMoves = 0;
int rejectedMoves = 0;
int capturedStones = 0;

void require(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(1);
    }
}

void verify(const Game& game) {
    constexpr std::uint32_t validMask = (1U << Game::SIZE) - 1U;

    for (int y = 0; y < Game::SIZE; ++y) {
        std::uint32_t black = 0;
        std::uint32_t white = 0;

        for (int x = 0; x < Game::SIZE; ++x) {
            const int value = game.board()[y][x];
            const std::uint32_t bit = 1U << x;

            if (value == 1)
                black |= bit;
            else if (value == 2)
                white |= bit;
        }

        require(black == game.blackRows()[y], "Black rows mismatch");

        require(white == game.whiteRows()[y], "White rows mismatch");

        require((black & white) == 0, "Overlapping stones");

        require(((game.blackRows()[y] | game.whiteRows()[y]) & ~validMask) == 0,
                "Invalid outside bits");
    }

    ++checks;
}

void testRawMutations() {
    Game game;

    verify(game);

    for (int y = 0; y < Game::SIZE; ++y) {
        for (int x = 0; x < Game::SIZE; ++x) {
            for (int value : {1, 2, 0}) {
                game.setCell(x, y, value);
                verify(game);
            }
        }
    }

    std::cout << "PASS: raw mutations\n";
}

void testCopies() {
    Game game;

    game.setCell(9, 9, 1);
    game.setCell(10, 10, 2);

    Game copy = game;

    copy.setCell(9, 9, 2);
    copy.setCell(10, 10, 0);

    verify(game);
    verify(copy);

    require(game.board()[9][9] == 1, "Original modified by copy");

    Game assigned;
    assigned = game;

    verify(assigned);

    std::cout << "PASS: copies and assignment\n";
}

void testMultiCapture() {
    Game game;

    game.setCell(10, 9, 2);
    game.setCell(11, 9, 2);
    game.setCell(12, 9, 1);

    game.setCell(9, 10, 2);
    game.setCell(9, 11, 2);
    game.setCell(9, 12, 1);

    verify(game);

    MoveChanges changes;

    require(game.play({9, 9}, 1, &changes), "Capture move rejected");

    require(game.captures[1] == 4, "Missing multiple capture");

    require(changes.count == 5, "Invalid changes count");

    verify(game);

    std::cout << "PASS: multiple captures\n";
}

void testRejectedMove() {
    Game game;

    game.setCell(8, 9, 1);
    game.setCell(10, 9, 1);
    game.setCell(9, 8, 1);
    game.setCell(9, 10, 1);

    const Game before = game;

    MoveChanges changes;

    require(!game.play({9, 9}, 1, &changes), "Double three accepted");

    require(changes.count == 0, "Rejected move has changes");

    require(game.board() == before.board(), "Rejected move modified board");

    require(game.blackRows() == before.blackRows(), "Rejected move modified black rows");

    require(game.whiteRows() == before.whiteRows(), "Rejected move modified white rows");

    verify(game);

    std::cout << "PASS: rejected move rollback\n";
}

void testRandomGames() {
    std::mt19937 rng(1101);

    for (int round = 0; round < 100; ++round) {
        Game game;
        int player = 1;

        verify(game);

        for (int attempt = 0; attempt < 1200 && !game.winner; ++attempt) {

            const Move move{static_cast<int>(rng() % Game::SIZE),
                            static_cast<int>(rng() % Game::SIZE)};

            const Game before = game;
            MoveChanges changes;

            const bool legal = game.play(move, player, &changes);

            verify(game);

            if (legal) {
                ++legalMoves;

                capturedStones += changes.count - 1;

                player = 3 - player;
            } else {
                ++rejectedMoves;

                require(game.board() == before.board(), "Illegal move changed board");

                require(game.blackRows() == before.blackRows(), "Illegal move changed black rows");

                require(game.whiteRows() == before.whiteRows(), "Illegal move changed white rows");
            }
        }
    }

    std::cout << "PASS: random games\n";
}

}

int main() {
    testRawMutations();
    testCopies();
    testMultiCapture();
    testRejectedMove();
    testRandomGames();

    std::cout << "CHECKS=" << checks << '\n'
              << "LEGAL_MOVES=" << legalMoves << '\n'
              << "REJECTED_MOVES=" << rejectedMoves << '\n'
              << "CAPTURED_STONES=" << capturedStones << '\n'
              << "RESULT=PASS\n";
}
