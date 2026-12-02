#pragma once

#include "game/Game.hpp"
#include "diagnostics/Profiling.hpp"
#include "diagnostics/SearchStats.hpp"

struct SearchResult {
    Move move{};
    int score = 0;
    double milliseconds = 0;
    SearchStats stats{};
    SearchTiming timing{};
    int reachedDepth = 0;
    bool timedOut = false;

    // Statistics of the selected iteration.
    // Work stats include interrupted iterations
    // and all participating workers.
    SearchStats workStats{};
    bool hasWorkStats = false;

    const SearchStats& totalWork() const noexcept {
        return hasWorkStats ? workStats : stats;
    }
};
