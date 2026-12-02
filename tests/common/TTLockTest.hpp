#pragma once

#include "memory/SharedTTConfig.hpp"

#include <string>

namespace GomokuTests {

inline void configureTTLockTest(int& argc, char** argv) {
    if (argc < 2)
        return;

    const std::string arg = argv[argc - 1];
    const std::string prefix = "--tt-lock=";

    if (arg.compare(0, prefix.size(), prefix) != 0)
        return;

    GomokuParallel::setTTLockForTests(arg.substr(prefix.size()));

    --argc;
    argv[argc] = nullptr;
}

} // namespace GomokuTests
