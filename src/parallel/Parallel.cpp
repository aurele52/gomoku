#include "parallel/Parallel.hpp"
#include "parallel/Common.hpp"

namespace GomokuParallel {

thread_local SharedTranspositionTable* currentSharedTT = nullptr;

} // namespace GomokuParallel

SharedTranspositionTable* ParallelSearch::activeSharedTT() noexcept {
    return GomokuParallel::currentSharedTT;
}
