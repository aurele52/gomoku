#pragma once

#include "diagnostics/Profiling.hpp"

#include <chrono>

namespace GomokuDiagnostics {

using Clock = std::chrono::steady_clock;

class Timer {
public:
    explicit Timer(TimingBucket* bucket) : bucket_(bucket) {
        if (bucket_) {
            ++bucket_->calls;
            start_ = Clock::now();
        }
    }

    ~Timer() {
        if (bucket_) {
            bucket_->nanoseconds +=
                std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - start_).count();
        }
    }

private:
    TimingBucket* bucket_;
    Clock::time_point start_{};
};

} // namespace GomokuDiagnostics
