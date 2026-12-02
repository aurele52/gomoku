#pragma once

#include <atomic>
#include "search/Search.hpp"
#include <optional>
#include <memory>
#include <limits>

#include <cstddef>
#include <vector>

// Lazy SMP search and concurrent transposition table.
class SharedTranspositionTable;

class ParallelSearch {
public:
    struct LazyCancelled {};

    struct LazyResult {
        SearchResult selected{};
        std::vector<SearchResult> workers;
        std::vector<std::uint8_t> workerCancelled;
        std::vector<std::uint8_t> workerCooperativeStops;

        std::size_t selectedWorker = 0;
        double milliseconds = 0;
    };

    static bool inLazyWorker() noexcept;
    static bool primaryLazyWorker() noexcept;
    static bool lazyCancellationRequested() noexcept;

    static bool lazyIterationEnabled(int depth, int target);

    static bool lazyRootOrderingEnabled() noexcept;

    static bool lazyInternalOrderingEnabled(int ply, int depth) noexcept;

    static std::size_t lazyInternalOrderingWindow() noexcept;

    static void diversifyRoot(std::vector<Move>& moves, const std::vector<int>& priorities,
                              std::size_t searchCount);

    static void diversifyInternal(std::vector<Move>& moves, const std::vector<int>& priorities);

    static SharedTranspositionTable* activeSharedTT() noexcept;

    static bool tryLazyTimed(const Search& reference, const Game& game, int player, int budgetMs,
                             SearchResult& result);

    static LazyResult lazyTimed(const Search& reference, const Game& game, int player,
                                unsigned threads, int budgetMs);
};

#include "memory/SharedTT.hpp"
