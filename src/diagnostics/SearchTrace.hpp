#pragma once

#include "game/Game.hpp"
#include "memory/Transposition.hpp"
#include "memory/Zobrist.hpp"
#include "search/SearchResult.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

struct SearchTrace {
    static constexpr int CELLS = Game::SIZE * Game::SIZE;

    using Entry = TranspositionTable::Entry;

    struct RootMove {
        Move move{-1, -1};

        bool eligible = false;
        bool attempted = false;
        bool legal = false;
        bool evaluated = false;

        bool scout = false;
        bool researched = false;

        int alpha = 0;
        int beta = 0;
        int score = 0;

        std::uint64_t childHash = 0;

        std::optional<Entry> tt;

        SearchStats branch{};

        void finishBranch(const SearchStats& after) noexcept {
            branch.nodes = after.nodes - branch.nodes;
            branch.evaluations = after.evaluations - branch.evaluations;
            branch.expanded = after.expanded - branch.expanded;
            branch.generated = after.generated - branch.generated;
            branch.cutoffs = after.cutoffs - branch.cutoffs;
            branch.ttProbes = after.ttProbes - branch.ttProbes;
            branch.ttHits = after.ttHits - branch.ttHits;
            branch.ttCutoffs = after.ttCutoffs - branch.ttCutoffs;
            branch.ttStores = after.ttStores - branch.ttStores;
            branch.lmrConsidered = after.lmrConsidered - branch.lmrConsidered;
            branch.lmrProtected = after.lmrProtected - branch.lmrProtected;
            branch.lmrReductions = after.lmrReductions - branch.lmrReductions;
            branch.lmrReducedPlies = after.lmrReducedPlies - branch.lmrReducedPlies;
            branch.lmrResearches = after.lmrResearches - branch.lmrResearches;
            branch.lmrFailLows = after.lmrFailLows - branch.lmrFailLows;
            branch.pvsScouts = after.pvsScouts - branch.pvsScouts;
            branch.pvsResearches = after.pvsResearches - branch.pvsResearches;
        }
    };

    struct Iteration {
        int depth = 0;
        Move move{-1, -1};
        int score = 0;

        double milliseconds = 0;
        std::uint64_t nodes = 0;

        Move proof{-1, -1};
        bool forkProof = false;
    };

    struct Worker {
        unsigned id = 0;

        Move move{-1, -1};

        int depth = 0;
        int score = 0;

        std::uint64_t nodes = 0;
        double milliseconds = 0;

        bool cancelled = false;
        bool cooperativeStop = false;
        bool timedOut = false;
    };

    // Pending data belongs to the current iteration.
    // Root data belongs to the last completed iteration.
    std::vector<RootMove> pending;
    std::vector<RootMove> root;

    std::vector<Iteration> iterations;
    std::vector<Worker> workers;

    std::array<std::array<int, CELLS>, 3> history{};
    std::array<std::array<Move, 2>, 64> killers{};

    std::vector<Move> ttLine;

    Move pendingProof{-1, -1};
    bool pendingForkProof = false;

    bool ttAvailable = false;
    int selectedWorker = -1;

    void begin() {
        pending.clear();

        pendingProof = {-1, -1};
        pendingForkProof = false;
    }

    void plan(const std::vector<Move>& moves, std::size_t searchable, bool extend = false) {
        if (!extend)
            pending.clear();

        const std::size_t previous = pending.size();

        pending.resize(moves.size());

        for (std::size_t i = previous; i < moves.size(); ++i)
            pending[i].move = moves[i];

        for (std::size_t i = 0; i < moves.size(); ++i)
            pending[i].eligible = i < searchable;
    }

    void complete(const SearchResult& result) {
        if (result.move.x < 0)
            return;

        iterations.push_back({result.reachedDepth, result.move, result.score, result.milliseconds,
                              result.stats.nodes, pendingProof, pendingForkProof});

        root.swap(pending);
    }

    // Snapshot taken after the search, not in Negamax.
    template <class Killers, class History>
    void ordering(const Killers& sourceKillers, const History& sourceHistory) {
        killers = sourceKillers;
        history = sourceHistory;
    }

    template <class Probe>
    void snapshotTT(const Game& game, int player, const SearchResult& result, Probe probe) {
        ttAvailable = true;
        ttLine.clear();

        // Probe only children actually evaluated at the root.
        for (auto& sample : root) {
            if (sample.legal && sample.evaluated)
                sample.tt = probe(sample.childHash);
        }

        // Reconstruct a legal line from the selected move
        // and sufficiently deep exact entries.
        // This is NOT a recorded principal variation.
        if (result.reachedDepth <= 0 || result.move.x < 0 || game.winner)
            return;

        Game position = game;

        if (!position.play(result.move, player))
            return;

        ttLine.push_back(result.move);

        int side = 3 - player;

        for (int remaining = result.reachedDepth - 1; remaining > 0 && !position.winner;
             --remaining) {

            const auto key = Zobrist::hash(position, side);
            const auto entry = probe(key);

            if (!entry || entry->bound != TranspositionTable::Bound::Exact ||
                entry->depth < remaining)
                break;

            const Move move = entry->bestMove;

            if (!position.play(move, side))
                break;

            ttLine.push_back(move);
            side = 3 - side;
        }
    }
};
