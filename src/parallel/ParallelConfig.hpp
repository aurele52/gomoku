#pragma once

#include <string>

namespace GomokuParallel {

struct ParallelConfig {
    unsigned threads = 4;
    std::string affinity;
};

// Configuree avant le lancement des workers.
// Lecture seule pendant les recherches.
inline ParallelConfig configuration;

} // namespace GomokuParallel
