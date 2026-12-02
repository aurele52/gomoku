#pragma once

#include "game/Game.hpp"
#include "evaluation/Behavior.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <chrono>

namespace Evaluation {

struct LineFeatures {
    std::int64_t patterns = 0;
    int freeThrees = 0;
    int openFours = 0;
    int captureMoves = 0;
};

// stockage compact des contributions
// individuelles. Les calculs et totaux restent larges.
struct PackedLineFeatures {
    std::int32_t patterns = 0;
    std::uint8_t freeThrees = 0;
    std::uint8_t openFours = 0;
    std::uint8_t captureMoves = 0;

    PackedLineFeatures& operator=(const LineFeatures& value) {
        patterns = static_cast<std::int32_t>(value.patterns);
        freeThrees = static_cast<std::uint8_t>(value.freeThrees);
        openFours = static_cast<std::uint8_t>(value.openFours);
        captureMoves = static_cast<std::uint8_t>(value.captureMoves);

        return *this;
    }

    operator LineFeatures() const {
        return {patterns, freeThrees, openFours, captureMoves};
    }
};

static_assert(sizeof(PackedLineFeatures) == 8, "PackedLineFeatures must occupy eight bytes");

// sauvegarde exacte d'une contribution.
struct SavedLine {
    std::uint32_t code = 0;
    std::array<PackedLineFeatures, 2> features{};
    std::uint8_t id = 0;
};

static_assert(sizeof(SavedLine) == 24);

// Une pose et seize captures au maximum.
// Chaque case appartient a quatre lignes.
//
struct EvaluationUndoState {
    // borne geometrique exacte.
    // Les captures sont situees sur les huit rayons
    // a une ou deux cases de la pierre posee.
    // Maximum : 5 + 5 + 7 + 7 lignes distinctes.
    static constexpr int MAX_LINES = 24;

    std::array<SavedLine, MAX_LINES> lines{};
    std::array<LineFeatures, 3> totals{};

    int count = 0;
    bool active = false;
};

int score(const Game& game, int player, const BehaviorProfile& behavior = {});

// cache d'evaluation par ligne.
//
// Ne modifie pas Game. Les contributions sont
// actualisees apres chaque transition d'etat.
//
// validation differentielle et profilage effectues.
class Incremental {
public:
    static constexpr int LINE_COUNT = 6 * Game::SIZE - 2;

    explicit Incremental(const Game& game);

    // Read-only access for the graphical inspector.
    static std::array<int, 5> inspectLine(int id);

    std::uint32_t inspectCode(int id) const {
        return codes_.at(id);
    }

    LineFeatures inspectFeatures(int player) const {
        return totals_.at(player);
    }

    // appliquer une transition legale.
    // Le cache doit correspondre au plateau parent.
    // after doit correspondre au plateau enfant.
    //
    // Les restaurations doivent respecter l'ordre LIFO.
    void apply(const Game& after, const MoveChanges& changes, int legalPlayer,
               EvaluationUndoState& state);

    void undo(EvaluationUndoState& state) noexcept;

    void update(const Game& after, const MoveChanges& changes, const Game* before = nullptr,
                int legalPlayer = 0);

    int score(const Game& game, int player, const BehaviorProfile& behavior = {}) const;

    bool sameState(const Incremental& other) const noexcept;

private:
    // actualisation commune avec
    // sauvegarde optionnelle des anciennes lignes.
    void updateImpl(const Game& after, const MoveChanges& changes, const Game* before,
                    int legalPlayer, EvaluationUndoState* undoState);

    // actualiser une seule ligne.
    void refreshLine(const Game& after, int lineId);

    std::array<std::array<PackedLineFeatures, 2>, LINE_COUNT> lines_{};

    std::array<LineFeatures, 3> totals_{};

    // encodages exacts en base 3.
    std::array<std::uint32_t, LINE_COUNT> codes_{};
};

// transition reversible paresseuse.
//
// Le cache reste dans l'etat parent tant que
// materialize() n'a pas ete appelee.
//
// Une meme transition peut etre reutilisee par
// plusieurs recherches PVS / LMR.
//
// L'objet doit etre detruit avant le ScopedMove
// correspondant, et respecter l'ordre LIFO.
class ScopedEvaluation {
public:
    explicit ScopedEvaluation(Incremental* cache, TimingBucket* undoTiming = nullptr) noexcept
        : cache_(cache), undoTiming_(undoTiming) {
    }

    ~ScopedEvaluation() noexcept {
        if (!state_ || !state_->active)
            return;

        if (undoTiming_) {
            const auto start = std::chrono::steady_clock::now();

            cache_->undo(*state_);

            const auto elapsed = std::chrono::steady_clock::now() - start;

            undoTiming_->nanoseconds += static_cast<std::uint64_t>(
                std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed).count());

            ++undoTiming_->calls;
        } else {
            cache_->undo(*state_);
        }
    }

    ScopedEvaluation(const ScopedEvaluation&) = delete;

    ScopedEvaluation& operator=(const ScopedEvaluation&) = delete;

    ScopedEvaluation(ScopedEvaluation&&) = delete;

    ScopedEvaluation& operator=(ScopedEvaluation&&) = delete;

    bool materialized() const noexcept {
        return state_ && state_->active;
    }

    void materialize(const Game& after, const MoveChanges& changes, int player) {
        if (!cache_ || materialized())
            return;

        state_.emplace();

        try {
            cache_->apply(after, changes, player, *state_);
        } catch (...) {
            // apply() garantit la restauration
            // en cas d'exception apres mutation.
            state_.reset();
            throw;
        }
    }

private:
    Incremental* cache_;
    TimingBucket* undoTiming_;

    // Ne pas construire les sauvegardes si une
    // coupure TT ou terminale evite la materialisation.
    std::optional<EvaluationUndoState> state_;
};

} // namespace Evaluation
