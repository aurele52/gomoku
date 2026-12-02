#pragma once

#include "diagnostics/DiagnosticOptions.hpp"
#include "parallel/ParallelConfig.hpp"

namespace GomokuApp {

struct Options {
    GomokuParallel::ParallelConfig parallel;
    GomokuDiagnostics::DiagnosticOptions diagnostics;
    int timeMs = 0;
    bool timeMsProvided = false;
    int depth = 2;

    bool engine = false;
    bool referee = false;
    bool web = false;
    int port = 8080;
};

Options arguments(int argc, char** argv);

} // namespace GomokuApp
