#include "game/Game.hpp"
#include "memory/Zobrist.hpp"

#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <vector>

void check(bool condition, const char* message) {
    if (!condition)
        throw std::runtime_error(message);
}

void testDeterminism() {
    Game game;
    game.setCell(9, 9, 1);

    Game copy = game;

    check(Zobrist::hash(game, 2) == Zobrist::hash(copy, 2),
          "Hash different pour deux etats identiques");

    std::cout << "PASS: determinisme\n";
}

void testStateChanges() {
    Game game;

    std::uint64_t original = Zobrist::hash(game, 1);

    check(original != Zobrist::hash(game, 2), "Joueur ignore");

    game.setCell(9, 9, 1);

    check(original != Zobrist::hash(game, 1), "Pierre ignoree");

    std::uint64_t stone = Zobrist::hash(game, 1);

    game.setCell(9, 9, 2);

    check(stone != Zobrist::hash(game, 1), "Couleur ignoree");

    game.setCell(9, 9, 1);
    game.captures[1] = 2;

    check(stone != Zobrist::hash(game, 1), "Captures joueur 1 ignorees");

    game.captures[1] = 0;
    game.captures[2] = 2;

    check(stone != Zobrist::hash(game, 1), "Captures joueur 2 ignorees");

    game.captures[2] = 0;
    game.winner = 1;

    check(stone != Zobrist::hash(game, 1), "Gagnant ignore");

    game.winner = 0;
    game.turns = 1;

    check(stone != Zobrist::hash(game, 1), "Nombre de tours ignore");

    std::cout << "PASS: composants de l'etat\n";
}

void testTransposition() {
    Game a;
    Game b;

    const std::vector<Move> first = {{3, 3}, {15, 15}, {4, 3}, {14, 15}};

    const std::vector<Move> second = {{4, 3}, {14, 15}, {3, 3}, {15, 15}};

    for (int i = 0; i < 4; ++i) {
        int player = i % 2 + 1;

        check(a.play(first[i], player), "Sequence A invalide");

        check(b.play(second[i], player), "Sequence B invalide");
    }

    check(a.board() == b.board() && a.captures == b.captures && a.turns == b.turns &&
              a.winner == b.winner,
          "Etats finaux differents");

    check(Zobrist::hash(a, 1) == Zobrist::hash(b, 1), "Transposition non reconnue");

    std::cout << "PASS: transposition\n";
}

void testCapture() {
    Game game;

    game.setCell(10, 9, 2);
    game.setCell(11, 9, 2);
    game.setCell(12, 9, 1);

    std::uint64_t before = Zobrist::hash(game, 1);

    check(game.play({9, 9}, 1), "Capture refusee");

    check(game.captures[1] == 2 && Zobrist::hash(game, 2) != before,
          "Etat apres capture incorrect");

    std::cout << "PASS: captures\n";
}

int main() {
    try {
        testDeterminism();
        testStateChanges();
        testTransposition();
        testCapture();

        std::cout << "TOUS LES TESTS ZOBRIST OK\n";
    } catch (const std::exception& error) {
        std::cerr << "FAIL: " << error.what() << '\n';
        return 1;
    }

    return 0;
}
