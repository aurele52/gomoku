#pragma once

#include <stdexcept>

inline void require(bool condition, const char* message) {
    if (!condition)
        throw std::runtime_error(message);
}
