#pragma once

#include <string>

namespace GomokuParallel {

enum class TTLockMode { Mutex, Atomic128 };

TTLockMode requestedTTLockMode();

// Configuration exclusivement destinee aux tests.
// Modifier uniquement avant la creation des tables/workers.
inline std::string ttLockTestOverride;

inline void setTTLockForTests(const std::string& mode) {
    ttLockTestOverride = mode;
}

} // namespace GomokuParallel
