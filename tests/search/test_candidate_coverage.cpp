#include "game/Game.hpp"

#include <array>
#include <chrono>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

constexpr int SIZE = Game::SIZE;

struct Stats {
    long legal = 0;
    long local = 0;
    long distant = 0;
    long wins = 0;
    long missedWins = 0;
    long captures = 0;
    long missedCaptures = 0;
    long defenses = 0;
    long missedDefenses = 0;
    long opponentWins = 0;
};

void add(Stats& a, const Stats& b) {
    a.legal += b.legal;
    a.local += b.local;
    a.distant += b.distant;
    a.wins += b.wins;
    a.missedWins += b.missedWins;
    a.captures += b.captures;
    a.missedCaptures += b.missedCaptures;
    a.defenses += b.defenses;
    a.missedDefenses += b.missedDefenses;
    a.opponentWins += b.opponentWins;
}

bool same(Move a, Move b) {
    return a.x == b.x && a.y == b.y;
}

// Oracle independant de Search::candidates().
// Teste effectivement les 361 cases avec Game::play().
std::vector<Move> immediateWins(const Game& game, int player) {
    std::vector<Move> result;

    if (game.winner != 0)
        return result;

    for (int y = 0; y < SIZE; ++y) {
        for (int x = 0; x < SIZE; ++x) {
            if (game.board()[y][x] != 0)
                continue;

            Game next = game;

            if (next.play({x, y}, player) && next.winner == player)
                result.push_back({x, y});
        }
    }

    return result;
}

// Reproduit uniquement la selection geometrique rayon 1.
// Aucun appel a Search.cpp ni aux priorites tactiques.
std::array<bool, SIZE * SIZE> localMask(const Game& game) {
    std::array<bool, SIZE * SIZE> mask{};
    bool hasStones = false;

    for (int y = 0; y < SIZE; ++y) {
        for (int x = 0; x < SIZE; ++x) {
            if (game.board()[y][x] == 0)
                continue;

            hasStones = true;

            for (int dy = -1; dy <= 1; ++dy) {
                for (int dx = -1; dx <= 1; ++dx) {
                    int nx = x + dx;
                    int ny = y + dy;

                    if (!game.inside(nx, ny))
                        continue;

                    if (game.board()[ny][nx] != 0)
                        continue;

                    mask[ny * SIZE + nx] = true;
                }
            }
        }
    }

    if (!hasStones)
        mask[(SIZE / 2) * SIZE + SIZE / 2] = true;

    return mask;
}

// Verifie les anciennes menaces en premier.
// Si elles sont bloquees, recontrole toutes les cases.
bool opponentCanWin(const Game& game, int opponent, const std::vector<Move>& previousThreats) {
    if (game.winner != 0)
        return false;

    for (Move move : previousThreats) {
        Game next = game;

        if (next.play(move, opponent) && next.winner == opponent)
            return true;
    }

    for (int y = 0; y < SIZE; ++y) {
        for (int x = 0; x < SIZE; ++x) {
            Move move{x, y};

            bool alreadyChecked = false;

            for (Move old : previousThreats) {
                if (same(move, old)) {
                    alreadyChecked = true;
                    break;
                }
            }

            if (alreadyChecked || game.board()[y][x] != 0)
                continue;

            Game next = game;

            if (next.play(move, opponent) && next.winner == opponent)
                return true;
        }
    }

    return false;
}

Stats audit(const std::string& name, const Game& game, int player) {
    Stats stats;

    if (game.winner != 0)
        throw std::runtime_error("Position terminale: " + name);

    const auto local = localMask(game);
    const int opponent = 3 - player;

    const auto enemyThreats = immediateWins(game, opponent);

    stats.opponentWins = static_cast<long>(enemyThreats.size());

    for (int y = 0; y < SIZE; ++y) {
        for (int x = 0; x < SIZE; ++x) {
            if (game.board()[y][x] != 0)
                continue;

            Move move{x, y};
            Game next = game;

            if (!next.play(move, player))
                continue;

            const bool nearby = local[y * SIZE + x];

            ++stats.legal;

            if (nearby)
                ++stats.local;
            else
                ++stats.distant;

            const bool winning = next.winner == player;

            const bool capturing = next.captures[player] > game.captures[player];

            if (winning) {
                ++stats.wins;
                if (!nearby)
                    ++stats.missedWins;
            }

            if (capturing) {
                ++stats.captures;
                if (!nearby)
                    ++stats.missedCaptures;
            }

            // Une defense neutralise toutes les
            // victoires immediates de l'adversaire.
            // Une victoire propre ou un nul
            // neutralisent aussi la menace.
            if (!enemyThreats.empty()) {
                const bool saved =
                    next.winner == player || next.winner == 3 ||
                    (next.winner == 0 && !opponentCanWin(next, opponent, enemyThreats));

                if (saved) {
                    ++stats.defenses;

                    if (!nearby)
                        ++stats.missedDefenses;
                }
            }
        }
    }

    std::cout << "CASE=" << name << " PLAYER=" << player << " LEGAL=" << stats.legal
              << " LOCAL=" << stats.local << " DISTANT=" << stats.distant << " WIN=" << stats.wins
              << " CAPTURE=" << stats.captures << " OPP_THREAT=" << stats.opponentWins
              << " DEFENSE=" << stats.defenses
              << " MISSED=" << stats.missedWins + stats.missedCaptures + stats.missedDefenses
              << '\n';

    return stats;
}

Game synthetic(int id) {
    Game game;

    if (id == 0) {
        // Victoire immediate par alignement.
        for (int x = 7; x <= 10; ++x)
            game.setCell(x, 9, 1);
        game.setCell(6, 9, 2);
    }

    if (id == 1 || id == 3) {
        // Capture gagnante pour le joueur 1.
        game.captures[1] = 8;
        game.setCell(10, 9, 2);
        game.setCell(11, 9, 2);
        game.setCell(12, 9, 1);
    }

    if (id == 2) {
        // Quatre adverse a bloquer.
        game.setCell(6, 9, 1);

        for (int x = 7; x <= 10; ++x)
            game.setCell(x, 9, 2);
    }

    return game;
}

void printSummary(const std::string& label, const Stats& stats) {
    std::cout << "\n===== " << label << " =====\n"
              << "LEGAL=" << stats.legal << '\n'
              << "LOCAL=" << stats.local << '\n'
              << "DISTANT=" << stats.distant << '\n'
              << "IMMEDIATE_WINS=" << stats.wins << '\n'
              << "MISSED_WINS=" << stats.missedWins << '\n'
              << "CAPTURES=" << stats.captures << '\n'
              << "MISSED_CAPTURES=" << stats.missedCaptures << '\n'
              << "DEFENSES=" << stats.defenses << '\n'
              << "MISSED_DEFENSES=" << stats.missedDefenses << '\n';
}

} // namespace

int main() {
    try {
        auto started = std::chrono::steady_clock::now();

        int count = 0;

        if (!(std::cin >> count) || count != 48)
            throw std::runtime_error("48 positions attendues");

        Stats historical{};

        for (int i = 0; i < count; ++i) {
            std::string name;
            int moves = 0;

            if (!(std::cin >> name >> moves))
                throw std::runtime_error("Entree invalide");

            Game game;

            for (int turn = 0; turn < moves; ++turn) {
                int x = -1;
                int y = -1;

                if (!(std::cin >> x >> y))
                    throw std::runtime_error("Coordonnees manquantes");

                if (!game.play({x, y}, 1 + turn % 2))
                    throw std::runtime_error("Ouverture illegale: " + name);

                if (game.winner != 0)
                    throw std::runtime_error("Ouverture deja terminee: " + name);
            }

            const int player = 1 + game.turns % 2;

            add(historical, audit(name, game, player));
        }

        printSummary("48 POSITIONS DU CORPUS", historical);

        const char* names[] = {"synthetic_alignment_win", "synthetic_capture_win",
                               "synthetic_mandatory_block", "synthetic_capture_defense"};

        Stats syntheticTotal{};

        for (int id = 0; id < 4; ++id) {
            Game game = synthetic(id);
            int player = id == 3 ? 2 : 1;

            Stats stats = audit(names[id], game, player);

            if (id < 2 && stats.wins == 0)
                throw std::runtime_error("Scenario gagnant non detecte");

            if (id >= 2 && stats.opponentWins == 0)
                throw std::runtime_error("Menace adverse non detectee");

            add(syntheticTotal, stats);
        }

        printSummary("4 SCENARIOS SYNTHETIQUES", syntheticTotal);

        Stats total = historical;
        add(total, syntheticTotal);

        const long missing = total.missedWins + total.missedCaptures + total.missedDefenses;

        const auto elapsed =
            std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();

        std::cout << "\n===== RESULTAT DE LA COUVERTURE =====\n"
                  << "POSITIONS=52\n"
                  << "TACTICAL_GAPS=" << missing << '\n'
                  << "SECONDS=" << elapsed << '\n'
                  << "RULES_ORACLE=Game::play\n"
                  << "SEARCH_CPP_USED=0\n"
                  << "PRODUCTION_MODIFIED=0\n"
                  << "STATUS="
                  << (missing == 0 ? "NO_GAPS_IN_TESTED_POSITIONS" : "TACTICAL_GAPS_FOUND") << '\n';

    } catch (const std::exception& e) {
        std::cerr << "AUDIT_ERROR=" << e.what() << '\n';
        return 1;
    }
}
