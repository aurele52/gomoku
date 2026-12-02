#include "evaluation/EvaluationInternal.hpp"
#include "evaluation/Behavior.hpp"
#include "evaluation/Evaluation.hpp"
#include "game/Game.hpp"
#include <array>
#include <cstdint>

#include <algorithm>
#include <stdexcept>

namespace Evaluation {

using Detail::Features;
using Detail::lineLayout;
using Detail::scanLine;
using Detail::scanEncodedLine;
using Detail::totalScore;

namespace {

void accumulateFeatures(Features& destination, const Features& source, int sign) {
    destination.patterns += static_cast<std::int64_t>(sign) * source.patterns;

    destination.freeThrees += sign * source.freeThrees;
    destination.openFours += sign * source.openFours;
    destination.captureMoves += sign * source.captureMoves;
}

} // namespace

// Construction initiale : evaluation des 112 lignes.
Incremental::Incremental(const Game& game) {
    const auto& layout = lineLayout();

    for (int i = 0; i < LINE_COUNT; ++i) {
        Features found[3]{};
        const auto& line = layout.lines[i];

        codes_[i] = scanLine(game, line.x, line.y, line.dx, line.dy, found);

        for (int player = 1; player <= 2; ++player) {
            lines_[i][player - 1] = found[player];

            accumulateFeatures(totals_[player], found[player], 1);
        }
    }
}

// Mise a jour directe des lignes modifiees.
void Incremental::update(const Game& after, const MoveChanges& changes, const Game* before,
                         int legalPlayer) {
    updateImpl(after, changes, before, legalPlayer, nullptr);
}

void Incremental::updateImpl(const Game& after, const MoveChanges& changes, const Game* before,
                             int legalPlayer, EvaluationUndoState* undoState) {
    const auto& layout = lineLayout();

    if (legalPlayer != 0 && legalPlayer != 1 && legalPlayer != 2)
        throw std::logic_error("Invalid legal transition player");

    if (changes.count < 0 || changes.count > 17)
        throw std::logic_error("nombre de modifications invalide");

    const auto saveLine = [&](int id) {
        if (!undoState)
            return;

        if (undoState->count >= EvaluationUndoState::MAX_LINES)
            throw std::logic_error("Evaluation undo capacity exceeded");

        auto& saved = undoState->lines[undoState->count];

        saved.id = static_cast<std::uint8_t>(id);
        saved.code = codes_[id];
        saved.features = lines_[id];

        ++undoState->count;
    };

    const auto updateCode = [&](Move move, int direction, bool placed, bool firstVisit) {
        const int id = layout.ids[direction][move.y][move.x];

        const std::uint32_t factor = layout.factors[direction][move.y][move.x];

        // Sauvegarder avant toute mutation.
        if (firstVisit)
            saveLine(id);

        std::uint32_t& code = codes_[id];

        // transition legale connue.
        // La premiere case est la pose.
        // Toutes les suivantes sont des captures.
        if (legalPlayer != 0) {
            if (placed) {
                code += static_cast<std::uint32_t>(legalPlayer) * factor;
            } else {
                code -= static_cast<std::uint32_t>(3 - legalPlayer) * factor;
            }

            return id;
        }

        // exploiter le plateau parent.
        // Le decodage reste disponible sans parent.
        const std::uint32_t previous =
            before ? static_cast<std::uint32_t>(before->cell(move.x, move.y))
                   : (code / factor) % 3U;

        const std::uint32_t current = static_cast<std::uint32_t>(after.cell(move.x, move.y));

        code = code - previous * factor + current * factor;

        return id;
    };

    // une pose sans capture modifie
    // exactement quatre lignes distinctes.
    if (changes.count == 1) {
        const Move move = changes.cells[0];

        if (!after.inside(move.x, move.y))
            throw std::logic_error("case modifiee invalide");

        for (int direction = 0; direction < 4; ++direction) {
            refreshLine(after, updateCode(move, direction, true, true));
        }

        return;
    }

    // Eviter les lignes en double, notamment
    // lorsqu'une capture touche plusieurs cases
    // appartenant a la meme ligne.
    std::array<bool, LINE_COUNT> dirty{};

    // Au maximum 4 lignes par case modifiee.
    std::array<int, 4 * 17> lineIds{};
    int lineCount = 0;

    for (int i = 0; i < changes.count; ++i) {
        const Move move = changes.cells[i];

        if (!after.inside(move.x, move.y))
            throw std::logic_error("case modifiee invalide");

        for (int direction = 0; direction < 4; ++direction) {

            // Actualiser chaque case, meme si sa
            // ligne a deja ete marquee comme modifiee.
            const int id = layout.ids[direction][move.y][move.x];

            const bool firstVisit = !dirty[id];

            updateCode(move, direction, i == 0, firstVisit);

            if (!firstVisit)
                continue;

            dirty[id] = true;

            lineIds[lineCount++] = id;
        }
    }

    for (int i = 0; i < lineCount; ++i)
        refreshLine(after, lineIds[i]);
}

// Sauvegarde des lignes avant modification du cache.
void Incremental::apply(const Game& after, const MoveChanges& changes, int legalPlayer,
                        EvaluationUndoState& state) {
    if (state.active)
        throw std::logic_error("EvaluationUndoState already active");

    if (legalPlayer != 1 && legalPlayer != 2)
        throw std::logic_error("Invalid evaluation transition player");

    if (changes.count < 1 || changes.count > 17)
        throw std::logic_error("Invalid evaluation transition count");

    // Valider toutes les coordonnees avant
    // la moindre mutation du cache.
    for (int i = 0; i < changes.count; ++i) {
        const Move move = changes.cells[i];

        if (!after.inside(move.x, move.y))
            throw std::logic_error("Invalid evaluation transition cell");

        const int expected = i == 0 ? legalPlayer : 0;

        if (after.cell(move.x, move.y) != expected)
            throw std::logic_error("Invalid evaluation child cell");
    }

    state.count = 0;
    state.totals = totals_;

    state.active = true;

    try {
        // Sauvegarde et actualisation fusionnees.
        // Le tableau dirty n'est construit qu'une fois.
        updateImpl(after, changes, nullptr, legalPlayer, &state);
    } catch (...) {
        undo(state);
        throw;
    }
}

// restauration directe, sans rescanner
// les lignes ni recalculer leurs contributions.
void Incremental::undo(EvaluationUndoState& state) noexcept {
    if (!state.active)
        return;

    for (int i = state.count - 1; i >= 0; --i) {
        const auto& saved = state.lines[i];

        codes_[saved.id] = saved.code;
        lines_[saved.id] = saved.features;
    }

    totals_ = state.totals;

    state.count = 0;
    state.active = false;
}

// Comparaison des champs logiques, sans le padding.
bool Incremental::sameState(const Incremental& other) const noexcept {
    if (codes_ != other.codes_)
        return false;

    const auto sameFeatures = [](const auto& a, const auto& b) {
        return a.patterns == b.patterns && a.freeThrees == b.freeThrees &&
               a.openFours == b.openFours && a.captureMoves == b.captureMoves;
    };

    for (int i = 0; i < LINE_COUNT; ++i) {
        for (int p = 0; p < 2; ++p) {
            if (!sameFeatures(lines_[i][p], other.lines_[i][p]))
                return false;
        }
    }

    for (int p = 0; p < 3; ++p) {
        if (!sameFeatures(totals_[p], other.totals_[p]))
            return false;
    }

    return true;
}

// Recalcul de la contribution d'une ligne modifiee.
void Incremental::refreshLine(const Game&, int lineId) {
    const auto& layout = lineLayout();
    const auto& line = layout.lines[lineId];

    Features found[3]{};

    scanEncodedLine(codes_[lineId], line.length, found);

    for (int player = 1; player <= 2; ++player) {
        auto& old = lines_[lineId][player - 1];

        accumulateFeatures(totals_[player], old, -1);

        old = found[player];

        accumulateFeatures(totals_[player], old, 1);
    }
}

std::array<int, 5> Incremental::inspectLine(int id) {
    const auto& line = lineLayout().lines.at(id);

    return {line.x, line.y, line.dx, line.dy, line.length};
}

int Incremental::score(const Game& game, int player, const BehaviorProfile& behavior) const {
    const std::int64_t difference = totalScore(game, player, totals_[player], behavior) -
                                    totalScore(game, 3 - player, totals_[3 - player], behavior);

    constexpr std::int64_t limit = 500000000;

    return static_cast<int>(std::clamp(difference, -limit, limit));
}

} // namespace Evaluation
