#pragma once

#include "game/Game.hpp"
#include "diagnostics/VerificationConfig.hpp"
#include "evaluation/Evaluation.hpp"
#include "diagnostics/Profiling.hpp"
#include "memory/Transposition.hpp"
#include "search/SearchResult.hpp"
#include "diagnostics/SearchTrace.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <vector>
#include <optional>

class Search {
    // implementation parallele separee.
    friend class ParallelSearch;

public:
    explicit Search(int depth, bool profile = false, bool useTT = true,
                    bool allocatePrivateTT = true, std::size_t privateTTKiB = 0);

    SearchResult bestMove(const Game& game, int player);

    static void setDefaultBudgetMs(int milliseconds);

    void setInspection(SearchTrace* inspection) noexcept {
        inspection_ = inspection;
    }

    // Read-only candidate inspection, outside Negamax.
    std::vector<Move> inspectCandidates(const Game& game, int player) const {
        return candidates(game, player);
    }

    // Configure before starting a search.
    void setBehaviorProfile(const Evaluation::BehaviorProfile& behavior) noexcept {
        behavior_ = behavior;
    }

    // Recherche progressive avec budget global en ms.
    SearchResult bestMoveTimed(const Game& game, int player, int budgetMs);

private:
    int depth_;
    bool profile_ = false;
    SearchTiming* activeTiming_ = nullptr;
    SearchStats* activeWorkStats_ = nullptr;
    bool useTT_ = true;
    static constexpr bool useIncremental_ = true;
    static constexpr bool checkIncremental_ = GomokuDiagnostics::verifyAlgorithms;
    Evaluation::BehaviorProfile behavior_{};
    static int defaultBudgetMs_;
    mutable TranspositionTable table_;
    SearchTrace* inspection_ = nullptr;

    void finishInspection(const Game& game, int player, const SearchResult& result) {
        if (!inspection_)
            return;

        inspection_->ordering(killers_, history_);

        if (useTT_ && table_.allocated()) {
            inspection_->snapshotTT(
                game, player, result,
                [this](std::uint64_t key) -> std::optional<TranspositionTable::Entry> {
                    const auto* entry = table_.find(key);

                    if (entry)
                        return *entry;

                    return std::nullopt;
                });
        }
    }

    bool storeTT(std::uint64_t key, int depth, int score, TranspositionTable::Bound bound,
                 Move bestMove) const;

    struct DeadlineReached {};

    // Meilleur coup de la derniere iteration terminee.
    Move previousIterationBest_{};
    bool iterating_ = false;
    bool deadlineActive_ = false;
    std::chrono::steady_clock::time_point deadline_{};

    void checkDeadline() const;

    // deadline absolue reutilisable.
    // ParallelSearch transmet une echeance commune.
    SearchResult bestMoveUntil(const Game& game, int player,
                               std::chrono::steady_clock::time_point started,
                               std::chrono::steady_clock::time_point deadline,
                               bool* cooperativeCancellation);

    static constexpr int MAX_KILLER_PLY = 64;

    // Each Search belongs to a single worker.
    // Recursive calls use different buffers.
    static constexpr int CANDIDATE_BUFFER_PLIES = 64;

    mutable std::array<std::vector<Move>, CANDIDATE_BUFFER_PLIES> candidateBuffers_;

    mutable std::array<std::array<Move, 2>, MAX_KILLER_PLY> killers_{};

    mutable std::array<std::array<int, Game::SIZE * Game::SIZE>, 3> history_{};

    std::vector<Move> candidates(const Game& game, int player, int ply = -1) const;

    void generateCandidates(const Game& game, int player, int ply, std::vector<Move>& moves) const;

    int evaluate(const Game& game, int player) const;

    int negamax(Game& game, int player, int depth, int alpha, int beta, SearchStats& stats,
                int ply = 1, Evaluation::Incremental* cache = nullptr,
                std::uint64_t incrementalHash = 0,
                Evaluation::ScopedEvaluation* pendingCache = nullptr,
                const MoveChanges* parentChanges = nullptr) const;
};
