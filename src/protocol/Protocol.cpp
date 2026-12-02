#include "protocol/Protocol.hpp"
#include "diagnostics/Reports.hpp"
#include "search/SearchResult.hpp"
#include "game/Game.hpp"
#include "search/Search.hpp"

#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>

// Protocole stable entre toutes les versions de l'IA.
//
// Entree :
// STATE player turns winner capturesX capturesO
// 19 lignes de 19 chiffres : 0=vide, 1=X, 2=O
//
// Sortie :
// MOVE x y score milliseconds nodes evaluations cutoffs

void engineProtocol(int depth, bool depthTrace) {
    Game game;
    std::string tag;
    int player = 0;

    if (!(std::cin >> tag >> player >> game.turns >> game.winner >> game.captures[1] >>
          game.captures[2]) ||
        tag != "STATE") {
        throw std::runtime_error("Protocole moteur : entete invalide");
    }

    if ((player != 1 && player != 2) || game.turns < 0 ||
        game.turns > Game::SIZE * Game::SIZE + 16 || game.captures[1] < 0 || game.captures[1] > 8 ||
        game.captures[1] % 2 != 0 || game.captures[2] < 0 || game.captures[2] > 8 ||
        game.captures[2] % 2 != 0 || game.winner != 0) {
        throw std::runtime_error("Protocole moteur : etat invalide");
    }

    for (int y = 0; y < Game::SIZE; ++y) {
        std::string row;

        if (!(std::cin >> row) || row.size() != Game::SIZE) {
            throw std::runtime_error("Protocole moteur : ligne invalide");
        }

        for (int x = 0; x < Game::SIZE; ++x) {
            if (row[x] < '0' || row[x] > '2') {
                throw std::runtime_error("Protocole moteur : pierre invalide");
            }

            game.setCell(x, y, row[x] - '0');
        }
    }

    Search ai(depth);
    SearchResult result = ai.bestMove(game, player);

    if (depthTrace)
        GomokuDiagnostics::reportDepth(result);

    std::cout << "MOVE " << result.move.x << ' ' << result.move.y << ' ' << result.score << ' '
              << std::fixed << std::setprecision(3) << result.milliseconds << ' '
              << result.stats.nodes << ' ' << result.stats.evaluations << ' '
              << result.stats.cutoffs << '\n';
}

// Arbitre commun : reutilise Game pour appliquer
// exactement les memes regles aux deux adversaires.
//
// Commandes :
// STATE
// PLAY x y
// QUIT
//
// Reponses :
// STATE ... suivi du plateau et END
// OK winner
// ILLEGAL

void refereeProtocol() {
    Game game;
    int player = 1;
    std::string command;

    while (std::cin >> command) {
        if (command == "STATE") {
            std::cout << "STATE " << player << ' ' << game.turns << ' ' << game.winner << ' '
                      << game.captures[1] << ' ' << game.captures[2] << '\n';

            for (int y = 0; y < Game::SIZE; ++y) {
                for (int x = 0; x < Game::SIZE; ++x)
                    std::cout << static_cast<int>(game.cell(x, y));

                std::cout << '\n';
            }

            std::cout << "END\n" << std::flush;
        } else if (command == "PLAY") {
            Move move;

            if (!(std::cin >> move.x >> move.y)) {
                throw std::runtime_error("Arbitre : coordonnees invalides");
            }

            if (!game.play(move, player)) {
                std::cout << "ILLEGAL\n" << std::flush;
                continue;
            }

            if (game.winner == 0)
                player = 3 - player;

            std::cout << "OK " << game.winner << '\n' << std::flush;
        } else if (command == "QUIT") {
            return;
        } else {
            throw std::runtime_error("Arbitre : commande inconnue");
        }
    }
}
