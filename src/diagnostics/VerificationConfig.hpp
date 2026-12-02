#pragma once

namespace GomokuDiagnostics {

#ifdef GOMOKU_TEST_VERIFY
inline constexpr bool verifyAlgorithms = true;
#else
inline constexpr bool verifyAlgorithms = false;
#endif

} // namespace GomokuDiagnostics
