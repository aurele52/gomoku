#pragma once

#include "tactics/ThreatSearch.hpp"

// Modeles de comparaison reserves aux tests.
namespace ThreatSearch {

inline bool existingFive(const Game& game, int player) {
    const int dirs[4][2] = {{1, 0}, {0, 1}, {1, 1}, {1, -1}};

    for (int y = 0; y < Game::SIZE; ++y) {
        for (int x = 0; x < Game::SIZE; ++x) {
            if (game.board()[y][x] != player)
                continue;

            for (const auto& d : dirs) {
                bool five = true;

                for (int i = 1; i < 5; ++i) {
                    int nx = x + i * d[0];
                    int ny = y + i * d[1];

                    if (!game.inside(nx, ny) || game.board()[ny][nx] != player) {
                        five = false;
                        break;
                    }
                }

                if (five)
                    return true;
            }
        }
    }

    return false;
}

inline bool potentialFiveFinish(const Game& game, Move move, int player) {
    const int dirs[4][2] = {{1, 0}, {0, 1}, {1, 1}, {1, -1}};

    for (const auto& d : dirs) {
        int count = 1;

        for (int sign : {-1, 1}) {
            for (int i = 1; i < 5; ++i) {
                int x = move.x + sign * i * d[0];
                int y = move.y + sign * i * d[1];

                if (!game.inside(x, y) || game.board()[y][x] != player)
                    break;

                ++count;
            }
        }

        if (count >= 5)
            return true;
    }

    return false;
}

inline bool potentialCaptureFinish(const Game& game, Move move, int player) {
    if (player != 1 && player != 2)
        return false;

    if (!game.inside(move.x, move.y) || game.board()[move.y][move.x] != 0)
        return false;

    const int opponent = 3 - player;
    int capturedStones = 0;

    // Une seule pose peut capturer plusieurs paires.
    // Ne pas supposer que deux captures seulement
    // sont possibles par coup.
    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            if (dx == 0 && dy == 0)
                continue;

            int x1 = move.x + dx;
            int y1 = move.y + dy;
            int x2 = move.x + 2 * dx;
            int y2 = move.y + 2 * dy;
            int x3 = move.x + 3 * dx;
            int y3 = move.y + 3 * dy;

            if (!game.inside(x3, y3))
                continue;

            if (game.board()[y1][x1] == opponent && game.board()[y2][x2] == opponent &&
                game.board()[y3][x3] == player)
                capturedStones += 2;
        }
    }

    return game.captures[player] + capturedStones >= 10;
}

inline Result verifyTwoTurnWin(const Game& game, int player, Move firstMove,
                               std::uint64_t maxProbes,
                               std::chrono::steady_clock::time_point deadline, bool fastFinishes,
                               bool allowSingleFinish = false, bool earlySingleBlock = false) {
    Result result;
    result.firstMove = firstMove;

    if (game.winner != 0 || (player != 1 && player != 2))
        return result;

    const int opponent = 3 - player;

    Game afterFirst;

    if (!probe(game, firstMove, player, afterFirst, result, maxProbes, deadline))
        return result;

    // Les victoires immediates sont deja traitees
    // ailleurs. Ici nous cherchons une combinaison.
    if (afterFirst.winner != 0)
        return result;

    // Repertorier toutes les cases qui feraient gagner
    // le joueur immediatement au tour suivant.
    std::vector<Move> winningMoves;

    // Un cinq provisoire peut devenir gagnant par
    // un coup distant. Ne pas filtrer dans ce cas.
    const bool alreadyFive = fastFinishes && existingFive(afterFirst, player);

    for (int y = 0; y < Game::SIZE; ++y) {
        for (int x = 0; x < Game::SIZE; ++x) {
            if (afterFirst.board()[y][x] != 0)
                continue;

            Move finishMove{x, y};

            if (fastFinishes && !alreadyFive &&
                !potentialFiveFinish(afterFirst, finishMove, player) &&
                !potentialCaptureFinish(afterFirst, finishMove, player))
                continue;

            Game finish;

            bool legal = probe(afterFirst, {x, y}, player, finish, result, maxProbes, deadline);

            if (result.exhausted)
                return result;

            if (legal && finish.winner == player)
                winningMoves.push_back({x, y});
        }
    }

    result.winningFinishes = winningMoves.size();

    // une seule fin gagnante peut suffire
    // lorsqu'aucune defense legale ne la neutralise.
    //
    // La preuve positive reste exacte : toutes les
    // reponses legales adverses sont verifiees plus bas.
    //
    // false : selection de reference.
    // true  : autoriser une unique fin gagnante.
    //
    if (winningMoves.size() < (allowSingleFinish ? 1U : 2U))
        return result;

    // refutation anticipee d'une finition unique.
    //
    // Une defense legale occupant l'unique case gagnante
    // elimine toutes les continuations de la liste actuelle.
    //
    // ATTENTION : si cette defense fait deja gagner
    // l'attaquant, elle ne peut pas refuter la preuve.
    //
    if (earlySingleBlock && winningMoves.size() == 1) {

        Game afterBlock;

        bool blockLegal = probe(afterFirst, winningMoves.front(), opponent, afterBlock, result,
                                maxProbes, deadline);

        if (result.exhausted)
            return result;

        if (blockLegal && afterBlock.winner != player) {

            ++result.legalReplies;
            return result;
        }
    }

    // Explorer TOUTES les reponses legales adverses.
    for (int y = 0; y < Game::SIZE; ++y) {
        for (int x = 0; x < Game::SIZE; ++x) {
            if (afterFirst.board()[y][x] != 0)
                continue;

            Game afterReply;

            bool legal =
                probe(afterFirst, {x, y}, opponent, afterReply, result, maxProbes, deadline);

            if (result.exhausted)
                return result;

            if (!legal)
                continue;

            ++result.legalReplies;

            // Une victoire adverse ou un nul invalide
            // la preuve de victoire forcee.
            if (afterReply.winner == opponent || afterReply.winner == 3)
                return result;

            // Le joueur a deja gagne, notamment
            // par resolution d'un cinq precedent.
            if (afterReply.winner == player)
                continue;

            bool canFinish = false;

            for (Move finishMove : winningMoves) {
                if (afterReply.board()[finishMove.y][finishMove.x] != 0)
                    continue;

                Game finish;

                bool finishLegal =
                    probe(afterReply, finishMove, player, finish, result, maxProbes, deadline);

                if (result.exhausted)
                    return result;

                if (finishLegal && finish.winner == player) {
                    canFinish = true;
                    break;
                }
            }

            // Au moins une defense empeche toutes
            // les fins gagnantes examinees.
            if (!canFinish)
                return result;
        }
    }

    // Eviter une preuve vacue sans reponse adverse.
    result.forced = result.legalReplies > 0;

    return result;
}

} // namespace ThreatSearch
