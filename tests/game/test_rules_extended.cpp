#include "game/Game.hpp"

#include <algorithm>
#include <iostream>
#include <numeric>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

void require(bool value, const std::string& message) {
    if (!value)
        throw std::runtime_error(message);
}

bool sameState(const Game& a, const Game& b) {
    return a.board() == b.board() && a.captures == b.captures && a.turns == b.turns &&
           a.winner == b.winner;
}

int countStones(const Game& game) {
    int count = 0;

    for (const auto& row : game.board()) {
        for (int cell : row)
            count += cell != 0;
    }

    return count;
}

void testCaptureDirections() {
    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            if (dx == 0 && dy == 0)
                continue;

            Game game;

            game.setCell(9 + dx, 9 + dy, 2);
            game.setCell(9 + 2 * dx, 9 + 2 * dy, 2);
            game.setCell(9 + 3 * dx, 9 + 3 * dy, 1);

            require(game.play({9, 9}, 1), "Capture refusee");

            require(game.captures[1] == 2, "Compteur incorrect");

            require(game.board()[9 + dy][9 + dx] == 0 && game.board()[9 + 2 * dy][9 + 2 * dx] == 0,
                    "Pierres non capturees");
        }
    }

    std::cout << "PASS: 8 directions de capture\n";
}

void testMultipleCaptures() {
    Game game;

    for (Move d : {Move{1, 0}, Move{0, 1}}) {
        game.setCell(9 + d.x, 9 + d.y, 2);
        game.setCell(9 + 2 * d.x, 9 + 2 * d.y, 2);
        game.setCell(9 + 3 * d.x, 9 + 3 * d.y, 1);
    }

    require(game.play({9, 9}, 1), "Double capture refusee");

    require(game.captures[1] == 4, "Quatre pierres attendues");

    require(countStones(game) == 3, "Nombre de pierres incorrect");

    std::cout << "PASS: captures multiples\n";
}

void testExactPairs() {
    Game one;

    one.setCell(10, 9, 2);
    one.setCell(11, 9, 1);

    require(one.play({9, 9}, 1), "Coup refuse");

    require(one.captures[1] == 0 && one.board()[9][10] == 2, "Capture d'une pierre seule");

    Game three;

    for (int x : {10, 11, 12})
        three.setCell(x, 9, 2);

    three.setCell(13, 9, 1);

    require(three.play({9, 9}, 1), "Coup refuse");

    require(three.captures[1] == 0 && three.board()[9][12] == 2, "Capture de trois pierres");

    std::cout << "PASS: paires exactes\n";
}

void testNoPassiveCapture() {
    Game game;

    game.setCell(6, 9, 1);
    game.setCell(7, 9, 2);
    game.setCell(9, 9, 1);

    require(game.play({8, 9}, 2), "Insertion refusee");

    require(game.board()[9][7] == 2 && game.board()[9][8] == 2 && game.captures[1] == 0,
            "Capture passive incorrecte");

    std::cout << "PASS: aucune capture passive\n";
}

void testBorderWins() {
    const int directions[4][2] = {{1, 0}, {0, 1}, {1, 1}, {1, -1}};

    for (const auto& d : directions) {
        Game game;

        int x = d[0] == 0 ? 18 : 14;
        int y = d[1] == -1 ? 4 : d[1] == 0 ? 18 : 14;

        for (int i = 0; i < 4; ++i)
            game.setCell(x + i * d[0], y + i * d[1], 1);

        Move last{x + 4 * d[0], y + 4 * d[1]};

        require(game.play(last, 1), "Alignement refuse");

        require(game.winner == 1, "Victoire en bordure absente");
    }

    std::cout << "PASS: alignements en bordure\n";
}

void testInvalidMoves() {
    Game game;

    require(game.play({9, 9}, 1), "Premier coup refuse");

    Game before = game;

    for (Move move : {Move{-1, 9}, Move{19, 9}, Move{9, -1}, Move{9, 19}, Move{9, 9}}) {
        require(!game.play(move, 2), "Coup invalide accepte");

        require(sameState(game, before), "Etat modifie apres refus");
    }

    require(!game.play({8, 8}, 0), "Joueur 0 accepte");

    require(!game.play({8, 8}, 3), "Joueur 3 accepte");

    require(sameState(game, before), "Etat modifie par joueur invalide");

    Game forbidden;

    forbidden.setCell(8, 9, 1);
    forbidden.setCell(10, 9, 1);
    forbidden.setCell(9, 8, 1);
    forbidden.setCell(9, 10, 1);

    Game original = forbidden;

    require(!forbidden.play({9, 9}, 1), "Double trois accepte");

    require(sameState(forbidden, original), "Double trois mal annule");

    std::cout << "PASS: coups invalides sans effets\n";
}

void testCaptureVictory() {
    Game game;

    game.captures[1] = 8;
    game.setCell(10, 9, 2);
    game.setCell(11, 9, 2);
    game.setCell(12, 9, 1);

    require(game.play({9, 9}, 1), "Capture gagnante refusee");

    require(game.winner == 1 && game.captures[1] == 10, "Victoire par capture absente");

    Game finished = game;

    require(!game.play({0, 0}, 2), "Coup apres victoire accepte");

    require(sameState(game, finished), "Partie terminee modifiee");

    std::cout << "PASS: victoire par captures\n";
}

void testThreeNearEdge() {
    Game game;

    game.setCell(0, 9, 1);
    game.setCell(1, 9, 1);
    game.setCell(2, 8, 1);
    game.setCell(2, 10, 1);

    require(game.play({2, 9}, 1), "Faux double trois en bordure");

    std::cout << "PASS: trois bloque par bordure\n";
}

void testRandomInvariants() {
    for (unsigned seed = 0; seed < 8; ++seed) {
        Game game;
        std::mt19937 rng(42U + seed);

        std::vector<int> slots(361);
        std::iota(slots.begin(), slots.end(), 0);

        int player = 1;

        for (int turn = 0; turn < 90 && game.winner == 0; ++turn) {

            std::shuffle(slots.begin(), slots.end(), rng);

            bool played = false;

            for (int index : slots) {
                int x = index % 19;
                int y = index / 19;

                if (game.board()[y][x] != 0)
                    continue;

                Game before = game;

                if (!game.play({x, y}, player)) {
                    require(sameState(game, before), "Coup refuse modifie l'etat");
                    continue;
                }

                played = true;

                require(game.turns == before.turns + 1, "Nombre de tours incorrect");

                require(game.board()[y][x] == player, "Pierre jouee absente");

                require(game.captures[1] % 2 == 0 && game.captures[2] % 2 == 0,
                        "Captures impaires");

                require(countStones(game) == game.turns - game.captures[1] - game.captures[2],
                        "Incoherence plateau/captures/tours");

                require(game.winner >= 0 && game.winner <= 3, "Gagnant invalide");

                player = 3 - player;
                break;
            }

            require(played, "Aucun coup legal trouve");
        }
    }

    std::cout << "PASS: 8 parties aleatoires\n";
}

} // namespace

int main() {
    try {
        testCaptureDirections();
        testMultipleCaptures();
        testExactPairs();
        testNoPassiveCapture();
        testBorderWins();
        testInvalidMoves();
        testCaptureVictory();
        testThreeNearEdge();
        testRandomInvariants();

        std::cout << "EXTENDED_RULES_TEST=PASS\n";
    } catch (const std::exception& e) {
        std::cerr << "FAIL: " << e.what() << '\n';
        return 1;
    }

    return 0;
}
