#include "game/Game.hpp"
#include "evaluation/Evaluation.hpp"

#include <algorithm>
#include <iostream>
#include <random>
#include <stdexcept>
#include <vector>

namespace {

int positions = 0;
int captures = 0;
int multipleCaptures = 0;
int rejected = 0;

void require(bool condition, const char* message) {
    if (!condition)
        throw std::runtime_error(message);
}

void verify(const Game& game, const Evaluation::Incremental& cache) {
    for (int player = 1; player <= 2; ++player) {
        require(cache.score(game, player) == Evaluation::score(game, player),
                "Divergence evaluation incrementale");
    }

    ++positions;
}

bool apply(Game& game, Evaluation::Incremental& cache, Move move, int player) {
    const Game before = game;
    MoveChanges changes{};

    if (!game.play(move, player, &changes)) {
        require(game.board() == before.board(), "Mutation apres coup interdit");

        require(game.captures == before.captures, "Captures modifiees apres refus");

        require(game.turns == before.turns, "Tours modifies apres refus");

        require(game.winner == before.winner, "Winner modifie apres refus");

        require(changes.count == 0, "MoveChanges non vide apres refus");

        ++rejected;
        verify(game, cache);

        return false;
    }

    require(changes.count >= 1 && changes.count <= 17, "Nombre de cases modifiees invalide");

    bool listed[Game::SIZE][Game::SIZE] = {};

    for (int i = 0; i < changes.count; ++i) {
        const Move cell = changes.cells[i];

        require(game.inside(cell.x, cell.y), "Case modifiee hors plateau");

        require(!listed[cell.y][cell.x], "Case modifiee dupliquee");

        listed[cell.y][cell.x] = true;
    }

    for (int y = 0; y < Game::SIZE; ++y) {
        for (int x = 0; x < Game::SIZE; ++x) {
            require(listed[y][x] == (before.board()[y][x] != game.board()[y][x]),
                    "MoveChanges incoherent");
        }
    }

    const int removed = game.captures[player] - before.captures[player];

    require(changes.count == 1 + removed, "Nombre de captures incoherent");

    if (removed > 0)
        ++captures;

    if (removed > 2)
        ++multipleCaptures;

    cache.update(game, changes);
    verify(game, cache);

    return true;
}

void testMultipleCaptures() {
    Game game;

    game.setCell(10, 9, 2);
    game.setCell(11, 9, 2);
    game.setCell(12, 9, 1);

    game.setCell(9, 10, 2);
    game.setCell(9, 11, 2);
    game.setCell(9, 12, 1);

    Evaluation::Incremental cache(game);

    verify(game, cache);

    require(apply(game, cache, {9, 9}, 1), "Double capture refusee");

    require(game.captures[1] == 4, "Double capture incorrecte");

    require(!apply(game, cache, {9, 9}, 2), "Case occupee acceptee");
}

void testRandomGames() {
    std::mt19937 rng(4210);

    for (int seed = 0; seed < 12; ++seed) {
        Game game;
        Evaluation::Incremental cache(game);

        verify(game, cache);

        for (int turn = 0; turn < 100 && game.winner == 0; ++turn) {
            std::vector<Move> moves;

            for (int y = 0; y < Game::SIZE; ++y) {
                for (int x = 0; x < Game::SIZE; ++x) {
                    if (game.board()[y][x] == 0)
                        moves.push_back({x, y});
                }
            }

            std::shuffle(moves.begin(), moves.end(), rng);

            const int player = game.turns % 2 + 1;

            bool played = false;

            for (Move move : moves) {
                if (apply(game, cache, move, player)) {
                    played = true;
                    break;
                }
            }

            if (!played)
                break;
        }
    }
}

} // namespace

int main() {
    try {
        testMultipleCaptures();
        testRandomGames();

        require(captures > 0, "Aucune capture testee");

        require(multipleCaptures > 0, "Aucune capture multiple testee");

        std::cout << "POSITIONS=" << positions << '\n'
                  << "CAPTURES=" << captures << '\n'
                  << "MULTIPLE_CAPTURES=" << multipleCaptures << '\n'
                  << "REJECTED_MOVES=" << rejected << '\n'
                  << "RESULT=PASS\n";

        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAIL: " << error.what() << '\n';
        return 1;
    }
}
