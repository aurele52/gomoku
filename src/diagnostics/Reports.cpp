#include "diagnostics/Reports.hpp"
#include "diagnostics/Profiling.hpp"
#include "search/SearchResult.hpp"
#include "game/Game.hpp"

#include <algorithm>
#include <iomanip>
#include <iostream>
#include <mutex>

namespace GomokuDiagnostics {

namespace {

void showSearch(const SearchResult& result, int depth) {
    std::cout << "IA: (" << result.move.x << ',' << result.move.y << ')'
              << " score=" << result.score << " profondeur=" << depth << " temps=" << std::fixed
              << std::setprecision(3) << result.milliseconds << "ms"
              << " noeuds=" << result.stats.nodes << " evaluations=" << result.stats.evaluations
              << " coupures=" << result.stats.cutoffs << '\n';
}

void printProfile(const SearchResult& result) {
    const SearchTiming& t = result.timing;

    auto ms = [](const TimingBucket& bucket) { return bucket.nanoseconds / 1000000.0; };

    double totalParts =
        ms(t.candidates) + ms(t.copies) + ms(t.plays) + ms(t.rules.undo) + ms(t.heuristic);

    double other = std::max(0.0, result.milliseconds - totalParts);

    std::cout << std::fixed << std::setprecision(4) << "PROFILE candidates_ms=" << ms(t.candidates)
              << " copies_ms=" << ms(t.copies) << " rules_ms=" << ms(t.plays)
              << " heuristic_ms=" << ms(t.heuristic) << " overhead_ms=" << other
              << " capture_ms=" << ms(t.rules.captures)
              << " double_three_ms=" << ms(t.rules.doubleThree)
              << " terminal_ms=" << ms(t.rules.terminal)
              << " defense_ms=" << ms(t.rules.defensiveCaptures)
              << " candidate_calls=" << t.candidates.calls << " copy_calls=" << t.copies.calls
              << " rule_calls=" << t.plays.calls << " apply_ms=" << ms(t.rules.apply)
              << " apply_calls=" << t.rules.apply.calls << " undo_ms=" << ms(t.rules.undo)
              << " undo_calls=" << t.rules.undo.calls
              << " undo_single_ms=" << ms(t.rules.undoSingle)
              << " undo_single_calls=" << t.rules.undoSingle.calls
              << " undo_capture_ms=" << ms(t.rules.undoCapture)
              << " undo_capture_calls=" << t.rules.undoCapture.calls
              << " heuristic_calls=" << t.heuristic.calls << '\n';
}

} // namespace

void reportBenchmark(const SearchResult& result, bool profile, bool tree) {
    showSearch(result, result.reachedDepth);

    if (profile) {
        printProfile(result);

        if (tree) {
            const SearchTiming& t = result.timing;

            auto ms = [](const TimingBucket& bucket) { return bucket.nanoseconds / 1000000.0; };

            std::cout << "DETAIL"
                      << " gather_ms=" << ms(t.candidateGather)
                      << " priority_ms=" << ms(t.candidatePriority)
                      << " sort_ms=" << ms(t.candidateSort)
                      << " output_ms=" << ms(t.candidateOutput)
                      << " cache_copy_ms=" << ms(t.cacheCopies)
                      << " cache_update_ms=" << ms(t.cacheUpdates)
                      << " cache_undo_ms=" << ms(t.cacheUndo)
                      << " five_anywhere_ms=" << ms(t.rules.fiveAnywhere)
                      << " gather_calls=" << t.candidateGather.calls
                      << " priority_calls=" << t.candidatePriority.calls
                      << " sort_calls=" << t.candidateSort.calls
                      << " output_calls=" << t.candidateOutput.calls
                      << " cache_copy_calls=" << t.cacheCopies.calls
                      << " cache_update_calls=" << t.cacheUpdates.calls
                      << " cache_undo_calls=" << t.cacheUndo.calls
                      << " five_anywhere_calls=" << t.rules.fiveAnywhere.calls << '\n';
        }
    }

    if (tree) {
        const auto& s = result.stats;

        std::cout << "TREE root_moves=" << s.rootMoves << " expanded=" << s.expanded
                  << " generated=" << s.generated << " max_branch=" << s.maxBranch
                  << " max_depth=" << s.maxDepth << " game_bytes=" << sizeof(Game) << '\n';
    }
}

void reportLmr(const SearchStats& stats) {
    static std::mutex reportMutex;
    const std::lock_guard<std::mutex> lock(reportMutex);

    std::cerr << "[LMR] considered=" << stats.lmrConsidered << " protected=" << stats.lmrProtected
              << " reductions=" << stats.lmrReductions << " researches=" << stats.lmrResearches
              << " fail_lows=" << stats.lmrFailLows << " reduced_plies=" << stats.lmrReducedPlies
              << " nodes=" << stats.nodes << " pvs_scouts=" << stats.pvsScouts
              << " pvs_researches=" << stats.pvsResearches << " max_ply=" << stats.maxDepth << '\n';
}

void reportDepth(const SearchResult& result) {
    std::cerr << "DEPTH_REPORT depth=" << result.reachedDepth
              << " timed_out=" << (result.timedOut ? 1 : 0) << '\n';

    const auto& work = result.totalWork();

    std::cerr << "WORK_REPORT"
              << " selected_nodes=" << result.stats.nodes << " nodes=" << work.nodes
              << " evaluations=" << work.evaluations << " cutoffs=" << work.cutoffs
              << " tactical_probes=" << work.tacticalProbes
              << " root_threat_probes=" << work.rootThreatProbes << " tt_probes=" << work.ttProbes
              << " tt_hits=" << work.ttHits << '\n';
}

} // namespace GomokuDiagnostics
