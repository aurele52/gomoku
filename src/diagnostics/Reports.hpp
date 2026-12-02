#pragma once

struct SearchResult;
struct SearchStats;

namespace GomokuDiagnostics {

void reportBenchmark(const SearchResult& result, bool profile, bool tree);

void reportDepth(const SearchResult& result);
void reportLmr(const SearchStats& stats);

// Configure une seule fois avant le lancement des recherches.
using RootReporter = void (*)(const SearchStats&);
inline RootReporter rootReporter = nullptr;

// Collecte facultative, sans chronometrage supplementaire.
struct RootReportScope {
    const SearchStats& stats;

    ~RootReportScope() {
        if (rootReporter)
            rootReporter(stats);
    }
};

} // namespace GomokuDiagnostics
