#include "game/GameInternal.hpp"
#include "game/Game.hpp"
#include <cstdint>

#include <stdexcept>

using GomokuGame::Timer;
using GomokuGame::timing;

// reutilisation de Game::play comme arbitre unique.
bool Game::apply(Move move, int player, UndoState& state) {
    Timer applyTimer(timing ? &timing->apply : nullptr);

    if (state.active)
        throw std::logic_error("UndoState already active");

    // eviter de sauvegarder un etat
    // pour les coups manifestement impossibles.
    state.changes.count = 0;

    if (winner != 0 || (player != 1 && player != 2) || !inside(move.x, move.y) ||
        cell(move.x, move.y) != 0)
        return false;

    state.captures = captures;
    state.turns = turns;
    state.winner = winner;
    state.player = player;
    state.fiveFlags = cachedFiveFlags_;
    state.active = true;

    try {
        if (!play(move, player, &state.changes)) {
            state.active = false;
            return false;
        }
    } catch (...) {
        undo(state);
        throw;
    }

    return true;
}

void Game::undo(UndoState& state) noexcept {
    if (!state.active)
        return;

    // mesurer uniquement les restaurations
    // effectives, pas les destructeurs de coups illegaux.
    Timer undoTimer(timing ? &timing->undo : nullptr);

    Timer categoryTimer(
        timing ? (state.changes.count == 1 ? &timing->undoSingle : &timing->undoCapture) : nullptr);

    // restauration specialisee.
    //
    // Contrat :
    // cells[0] est la pierre nouvellement posee.
    // Les autres cellules sont des pierres capturees.
    //
    // Les autres donnees du plateau sont inchangees.
    // Le cache des cinq sera restaure en fin d'Undo.

    const int count = state.changes.count;

    if (count > 0) {
        auto& ownRows = state.player == 1 ? blackRows_ : whiteRows_;

        const Move placed = state.changes.cells[0];

        ownRows[placed.y] &= ~(1U << placed.x);

        board_[placed.y][placed.x] = 0;

        // Chemin rapide : aucune capture.
        // Environ 91 % des restaurations a P8.
        if (count > 1) {
            const int other = 3 - state.player;

            auto& enemyRows = other == 1 ? blackRows_ : whiteRows_;

            for (int i = count - 1; i >= 1; --i) {
                const Move captured = state.changes.cells[i];

                enemyRows[captured.y] |= 1U << captured.x;

                board_[captured.y][captured.x] = static_cast<std::uint8_t>(other);
            }
        }
    }

    captures = state.captures;
    turns = state.turns;
    winner = state.winner;

    // Restaurer exactement le cache du parent.
    cachedFiveFlags_ = state.fiveFlags;

    state.active = false;
    state.changes.count = 0;
}

bool Game::sameState(const Game& other) const noexcept {
    return board_ == other.board_ && blackRows_ == other.blackRows_ &&
           whiteRows_ == other.whiteRows_ && captures == other.captures && turns == other.turns &&
           winner == other.winner && cachedFiveFlags_ == other.cachedFiveFlags_;
}
