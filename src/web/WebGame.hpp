#pragma once

#include "game/Game.hpp"
#include "evaluation/Behavior.hpp"
#include "search/Search.hpp"
#include "diagnostics/SearchTrace.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace GomokuWeb {

struct PlayedMove {
    Move move;
    int player;
};

struct WebGame {
    Game game;
    std::string mode = "human-ai";
    static constexpr int DEFAULT_DEPTH = 10;
    static constexpr int MAX_MOVES = Game::SIZE * Game::SIZE + 16;
    int depth = DEFAULT_DEPTH;
    std::vector<PlayedMove> history;
    Evaluation::BehaviorHistory behavior;
    SearchResult lastSearch{};
    std::optional<SearchTrace> lastInspection;
    std::uint64_t lastSearchHash = 0;
    int lastSearchTurn = 0;
    int lastSearchPlayer = 0;
    bool hasSearch = false;
    Move hint{-1, -1};

    int player() const;

    void reset(const std::string& newMode, int newDepth);

    void move(Move move);

    void compute(bool apply, bool trace = false);

    WebGame replay(std::size_t count) const;

    void undo();

    static WebGame fromMoves(const std::string& newMode, int newDepth, int count,
                             const std::string& encoded);

    std::string json() const;
};

} // namespace GomokuWeb
