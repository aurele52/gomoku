#pragma once

namespace GomokuDiagnostics {

struct DiagnosticOptions {
    bool bench = false;
    bool profile = false;
    bool tree = false;
    bool lmrStats = false;
    int runs = 3;
};

} // namespace GomokuDiagnostics
