#pragma once

#include "parallel/Parallel.hpp"

namespace GomokuParallel {

extern thread_local SharedTranspositionTable* currentSharedTT;

class ScopedSharedTT {
public:
    explicit ScopedSharedTT(SharedTranspositionTable* table) noexcept : previous_(currentSharedTT) {
        currentSharedTT = table;
    }

    ~ScopedSharedTT() noexcept {
        currentSharedTT = previous_;
    }

    ScopedSharedTT(const ScopedSharedTT&) = delete;
    ScopedSharedTT& operator=(const ScopedSharedTT&) = delete;

private:
    SharedTranspositionTable* previous_;
};

} // namespace GomokuParallel
