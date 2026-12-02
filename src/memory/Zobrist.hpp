#pragma once

#include "game/Game.hpp"

#include <cstdint>
#include <stdexcept>

namespace Zobrist {

// Melange deterministe de 64 bits.
inline std::uint64_t mix(std::uint64_t value) {
    value += 0x9e3779b97f4a7c15ULL;
    value = (value ^ (value >> 30)) * 0xbf58476d1ce4e5b9ULL;
    value = (value ^ (value >> 27)) * 0x94d049bb133111ebULL;
    return value ^ (value >> 31);
}

// Chaque pierre recoit une cle pseudo-aleatoire
// dependant de sa position et de sa couleur.
inline std::uint64_t hash(const Game& game, int player) {
    std::uint64_t value = mix(0x61b42a9c317de850ULL);

    for (int y = 0; y < Game::SIZE; ++y) {
        for (int x = 0; x < Game::SIZE; ++x) {
            int stone = game.cell(x, y);

            if (stone != 1 && stone != 2)
                continue;

            std::uint64_t index = static_cast<std::uint64_t>((y * Game::SIZE + x) * 2 + stone - 1);

            value ^= mix(0x218d45a7e31b9c60ULL + index);
        }
    }

    // Le joueur au trait change la position
    // du point de vue de la recherche.
    value ^= mix(0x3946a1d85c720e13ULL + static_cast<std::uint64_t>(player));

    // Les captures influencent les conditions
    // de victoire meme a plateau identique.
    value ^= mix(0xa831d4e659207bfcULL + static_cast<std::uint64_t>(game.captures[1]));

    value ^= mix(0xc472e9b158306afdULL + static_cast<std::uint64_t>(game.captures[2]));

    value ^= mix(0x7124f0c9a36de58bULL + static_cast<std::uint64_t>(game.winner));

    value ^= mix(0xd519b34e8a6207fcULL + static_cast<std::uint64_t>(game.turns));

    return value;
}

// transition Zobrist sans plateau parent.
//
// Contrat : MoveChanges provient d'un Game::play
// ou Game::apply legal.
// cells[0] = pose, cells[1..count-1] = captures.
inline std::uint64_t nextHash(std::uint64_t hash, const std::array<int, 3>& previousCaptures,
                              int previousWinner, int previousTurns, const Game& after,
                              const MoveChanges& changes, int player) {
    auto update = [&hash](std::uint64_t seed, int oldValue, int newValue) {
        if (oldValue == newValue)
            return;

        hash ^= mix(seed + static_cast<std::uint64_t>(oldValue));

        hash ^= mix(seed + static_cast<std::uint64_t>(newValue));
    };

    update(0x3946a1d85c720e13ULL, player, 3 - player);

    update(0xa831d4e659207bfcULL, previousCaptures[1], after.captures[1]);

    update(0xc472e9b158306afdULL, previousCaptures[2], after.captures[2]);

    update(0x7124f0c9a36de58bULL, previousWinner, after.winner);

    update(0xd519b34e8a6207fcULL, previousTurns, after.turns);

    if (changes.count < 1 || changes.count > 17)
        throw std::logic_error("Invalid MoveChanges count");

    if (player != 1 && player != 2)
        throw std::logic_error("Invalid transition player");

    for (int i = 0; i < changes.count; ++i) {
        const Move move = changes.cells[i];

        if (!after.inside(move.x, move.y))
            throw std::logic_error("Invalid changed cell");

        // XOR est symetrique : la meme operation
        // ajoute une pierre ou retire une pierre.
        const int stone = i == 0 ? player : 3 - player;

        const std::uint64_t index =
            static_cast<std::uint64_t>((move.y * Game::SIZE + move.x) * 2 + stone - 1);

        hash ^= mix(0x218d45a7e31b9c60ULL + index);
    }

    return hash;
}

// Surcharge utilisable directement avec Apply/Undo.
inline std::uint64_t nextHash(std::uint64_t hash, const Game& after, const UndoState& state) {
    if (!state.active)
        throw std::logic_error("Inactive UndoState for Zobrist");

    return nextHash(hash, state.captures, state.winner, state.turns, after, state.changes,
                    state.player);
}

} // namespace Zobrist
