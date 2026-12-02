#pragma once

#include "game/Game.hpp"

// transition reversible protegee par RAII.
//
// Garantit la restauration du plateau en sortie de scope,
// y compris lors d'un retour anticipe ou d'une exception.
//
// Les transitions imbriquees doivent respecter l'ordre LIFO.
class ScopedMove {
public:
    ScopedMove(Game& game, Move move, int player)
        : game_(game), state_{}, legal_(game_.apply(move, player, state_)) {
    }

    ~ScopedMove() noexcept {
        game_.undo(state_);
    }

    ScopedMove(const ScopedMove&) = delete;
    ScopedMove& operator=(const ScopedMove&) = delete;

    ScopedMove(ScopedMove&&) = delete;
    ScopedMove& operator=(ScopedMove&&) = delete;

    explicit operator bool() const noexcept {
        return legal_;
    }

    const MoveChanges& changes() const noexcept {
        return state_.changes;
    }

    const UndoState& state() const noexcept {
        return state_;
    }

private:
    Game& game_;
    UndoState state_;
    bool legal_;
};
