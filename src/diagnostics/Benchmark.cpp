#include "diagnostics/Benchmark.hpp"
#include "diagnostics/Reports.hpp"
#include "app/Options.hpp"
#include "game/Game.hpp"
#include "search/Search.hpp"

#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace GomokuApp {

namespace {

Game benchmarkBoard() {
    Game game;

    const std::vector<Move> moves = {{9, 9},  {9, 10}, {10, 9}, {8, 9},   {10, 10},
                                     {8, 10}, {11, 9}, {7, 9},  {11, 10}, {7, 10}};

    int player = 1;

    for (Move move : moves) {
        if (!game.play(move, player)) {
            throw std::runtime_error("Position de benchmark invalide");
        }

        player = 3 - player;
    }

    return game;
}

} // namespace

void benchmark(const Options& options) {
    Game game = benchmarkBoard();

    int player = game.turns % 2 == 0 ? 1 : 2;
    double total = 0.0;

    std::cout << "BENCH depth=" << options.depth << " runs=" << options.diagnostics.runs
              << " position=10_coups\n";

    for (int i = 0; i < options.diagnostics.runs; ++i) {
        Search ai(options.depth, options.diagnostics.profile);

        SearchResult result = ai.bestMove(game, player);

        std::cout << "run=" << i + 1 << ' ';

        GomokuDiagnostics::reportBenchmark(result, options.diagnostics.profile,
                                           options.diagnostics.tree);

        total += result.milliseconds;
    }

    std::cout << "moyenne=" << std::fixed << std::setprecision(3)
              << total / options.diagnostics.runs << "ms\n";
}

} // namespace GomokuApp
