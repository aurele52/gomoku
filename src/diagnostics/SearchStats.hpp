#pragma once

#include <algorithm>
#include <cstdint>

struct SearchStats {
    std::uint64_t nodes = 0;
    std::uint64_t evaluations = 0;
    std::uint64_t cutoffs = 0;
    std::uint64_t expanded = 0;
    std::uint64_t generated = 0;
    std::uint64_t rootMoves = 0;
    std::uint64_t rootPvPromotions = 0;
    std::uint64_t rootThreatProbes = 0;
    std::uint64_t rootForcedWins = 0;

    std::uint64_t ttProbes = 0;
    std::uint64_t ttHits = 0;
    std::uint64_t ttCutoffs = 0;
    std::uint64_t ttStores = 0;
    std::uint64_t lmrReductions = 0;
    std::uint64_t lmrResearches = 0;
    std::uint64_t lmrFailLows = 0;
    std::uint64_t lmrReducedPlies = 0;
    std::uint64_t lmrConsidered = 0;
    std::uint64_t lmrProtected = 0;
    std::uint64_t pvsScouts = 0;
    std::uint64_t pvsResearches = 0;
    std::uint64_t tacticalProbes = 0;
    std::uint64_t rootImmediateWins = 0;
    std::uint64_t rootSafeDefenses = 0;
    std::uint64_t rootOpponentThreats = 0;
    std::uint64_t maxBranch = 0;
    int maxDepth = 0;

    void merge(const SearchStats& src) noexcept {
        nodes += src.nodes;
        evaluations += src.evaluations;
        cutoffs += src.cutoffs;
        expanded += src.expanded;
        generated += src.generated;
        rootMoves += src.rootMoves;
        rootPvPromotions += src.rootPvPromotions;
        rootThreatProbes += src.rootThreatProbes;
        rootForcedWins += src.rootForcedWins;
        ttProbes += src.ttProbes;
        ttHits += src.ttHits;
        ttCutoffs += src.ttCutoffs;
        ttStores += src.ttStores;
        lmrReductions += src.lmrReductions;
        lmrResearches += src.lmrResearches;
        lmrFailLows += src.lmrFailLows;
        lmrReducedPlies += src.lmrReducedPlies;
        lmrConsidered += src.lmrConsidered;
        lmrProtected += src.lmrProtected;
        pvsScouts += src.pvsScouts;
        pvsResearches += src.pvsResearches;
        tacticalProbes += src.tacticalProbes;
        rootImmediateWins += src.rootImmediateWins;
        rootSafeDefenses += src.rootSafeDefenses;
        rootOpponentThreats += src.rootOpponentThreats;
        maxBranch = std::max(maxBranch, src.maxBranch);
        maxDepth = std::max(maxDepth, src.maxDepth);
    }
};
