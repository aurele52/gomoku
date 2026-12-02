#pragma once

#include <array>
#include <cstdint>
#include "diagnostics/Profiling.hpp"

struct Move {
    int x = -1;
    int y = -1;
};

// uniquement les cases modifiees
// par un coup legal. 1 pose + 16 captures max.
// coordonnees compactes pour les transitions.
// Le plateau 19x19 et la sentinelle -1 tiennent
// dans deux entiers signes de 8 bits.
//
// Move reste inchange dans le reste du moteur.
struct PackedMove {
    std::int8_t x = -1;
    std::int8_t y = -1;

    constexpr PackedMove() noexcept = default;

    constexpr PackedMove(int xx, int yy) noexcept
        : x(static_cast<std::int8_t>(xx)), y(static_cast<std::int8_t>(yy)) {
    }

    constexpr PackedMove(Move move) noexcept : PackedMove(move.x, move.y) {
    }

    constexpr operator Move() const noexcept {
        return {static_cast<int>(x), static_cast<int>(y)};
    }
};

static_assert(sizeof(PackedMove) == 2);

struct MoveChanges {
    std::array<PackedMove, 17> cells{};
    // au maximum 17 cases modifiees.
    std::int8_t count = 0;
};

static_assert(sizeof(MoveChanges) == 35);

// informations necessaires pour annuler
// exactement un coup legal, sans copier Game.
struct UndoState {
    MoveChanges changes{};
    std::array<int, 3> captures{};
    int turns = 0;
    int winner = 0;
    std::uint8_t player = 0;
    std::uint8_t fiveFlags = 0;
    bool active = false;
};

static_assert(sizeof(UndoState) <= 64);

class Game {
public:
    static constexpr int SIZE = 19;
    static GameTiming* setTiming(GameTiming* timing);

    using Board = std::array<std::array<std::uint8_t, SIZE>, SIZE>;

    // Lecture rapide : les coordonnees doivent etre valides.
    // Centralise les acces sans exposer le stockage interne.
    inline int cell(int x, int y) const {
        return board_[y][x];
    }

    const Board& board() const {
        return board_;
    }

    // Modification brute pour les transitions internes,
    // les importations et les positions de test.
    // Ne modifie ni turns, ni captures, ni winner.
    using Rows = std::array<std::uint32_t, SIZE>;

    const Rows& blackRows() const {
        return blackRows_;
    }

    const Rows& whiteRows() const {
        return whiteRows_;
    }

    inline void setCell(int x, int y, int value) {
        const std::uint32_t bit = 1U << x;

        // Retirer l'ancienne occupation.
        blackRows_[y] &= ~bit;
        whiteRows_[y] &= ~bit;

        // Ajouter la nouvelle occupation.
        if (value == 1)
            blackRows_[y] |= bit;
        else if (value == 2)
            whiteRows_[y] |= bit;

        board_[y][x] = static_cast<std::uint8_t>(value);
        cachedFiveFlags_ = 0xffU;
    }

    std::array<int, 3> captures{};

    int turns = 0;
    int winner = 0;

    // fonction courte visible du compilateur.
    inline bool inside(int x, int y) const {
        return x >= 0 && x < SIZE && y >= 0 && y < SIZE;
    }
    bool play(Move move, int player, MoveChanges* changes = nullptr);
    // Applique un coup en enregistrant son etat precedent.
    // Chaque UndoState actif doit etre annule dans l'ordre LIFO.
    bool apply(Move move, int player, UndoState& state);

    // Annule un coup precedemment applique.
    void undo(UndoState& state) noexcept;

    // Comparaison exacte des champs logiques et des caches.
    bool sameState(const Game& other) const noexcept;

private:
    Board board_{};

    // bits 1 et 2 = presence d'un cinq.
    // 0xff = etat inconnu apres modification brute.
    std::uint8_t cachedFiveFlags_ = 0;

    Rows blackRows_{};
    Rows whiteRows_{};

    // mutations internes specialisees.
    //
    // Preconditions :
    // - placeKnownEmpty : la case est vide.
    // - clearKnownStone : la case contient player.
    //
    // Ne pas utiliser pour importer une position.

    inline void placeKnownEmpty(int x, int y, int player) noexcept {
        auto& rows = player == 1 ? blackRows_ : whiteRows_;

        rows[y] |= 1U << x;

        board_[y][x] = static_cast<std::uint8_t>(player);

        cachedFiveFlags_ = 0xffU;
    }

    inline void clearKnownStone(int x, int y, int player) noexcept {
        auto& rows = player == 1 ? blackRows_ : whiteRows_;

        rows[y] &= ~(1U << x);

        board_[y][x] = 0;

        cachedFiveFlags_ = 0xffU;
    }

    int capturePairs(Move move, int player, MoveChanges* changes = nullptr);
    int freeThreeCount(Move move, int player) const;
    bool hasFiveAnywhere(int player) const;
    bool canBreakFiveByCapture(int owner) const;
    bool isFull() const;
};
