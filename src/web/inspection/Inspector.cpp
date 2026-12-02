#include "web/inspection/Inspector.hpp"
#include "evaluation/Evaluation.hpp"
#include "game/Game.hpp"
#include <ios>
#include <ostream>
#include "search/Search.hpp"
#include "memory/Zobrist.hpp"

#include <array>
#include <cstdint>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <string>

namespace Inspector {

std::string hex(std::uint64_t value) {
    std::ostringstream out;

    out << "0x" << std::hex << std::setw(16) << std::setfill('0') << value;

    return out.str();
}

namespace {

constexpr int SIZE = Game::SIZE;
constexpr int CELLS = SIZE * SIZE;

using Keys = std::array<std::array<std::uint64_t, 3>, CELLS>;

// Derive the actual stone keys from the engine's hash function.
// No duplicated seed or random-number generator.
const Keys& stoneKeys() {
    static const Keys keys = [] {
        Keys result{};
        const Game empty;
        const auto base = Zobrist::hash(empty, 1);

        for (int y = 0; y < SIZE; ++y) {
            for (int x = 0; x < SIZE; ++x) {
                for (int player = 1; player <= 2; ++player) {
                    Game single = empty;
                    single.setCell(x, y, player);

                    result[y * SIZE + x][player] = Zobrist::hash(single, 1) ^ base;
                }
            }
        }

        return result;
    }();

    return keys;
}

void featuresJson(std::ostream& out, const Evaluation::Incremental& cache) {
    out << "[null";

    for (int player = 1; player <= 2; ++player) {
        const auto f = cache.inspectFeatures(player);

        out << ",{\"patterns\":" << f.patterns << ",\"freeThrees\":" << f.freeThrees
            << ",\"openFours\":" << f.openFours << ",\"captureMoves\":" << f.captureMoves << '}';
    }

    out << ']';
}

} // namespace

std::string position(const Game& game, int player, const Evaluation::BehaviorProfile& behavior,
                     const std::string& stateJson, int onlyIndex) {
    if (onlyIndex < -1 || onlyIndex >= CELLS)
        throw std::runtime_error("Intersection invalide");
    const auto& keys = stoneKeys();
    const auto hash = Zobrist::hash(game, player);

    const Evaluation::Incremental initialCache(game);
    Evaluation::Incremental cache = initialCache;

    std::uint64_t stonesHash = 0;

    for (int y = 0; y < SIZE; ++y) {
        for (int x = 0; x < SIZE; ++x) {
            stonesHash ^= keys[y * SIZE + x][game.cell(x, y)];
        }
    }

    std::array<int, CELLS> ranks{};

    // No TT allocation and no recursive search.
    if (!game.winner) {
        Search probe(1, false, false, false);

        const auto moves = probe.inspectCandidates(game, player);

        int rank = 0;

        for (Move move : moves)
            ranks[move.y * SIZE + move.x] = ++rank;
    }

    std::ostringstream out;

    out << "{\"position\":" << stateJson << ",\"hash\":\"" << hex(hash) << '"'
        << ",\"stonesHash\":\"" << hex(stonesHash) << '"' << ",\"metadataHash\":\""
        << hex(hash ^ stonesHash) << '"' << ",\"staticScore\":" << Evaluation::score(game, player)
        << ",\"dynamicScore\":" << Evaluation::score(game, player, behavior);

    out << ",\"features\":";
    featuresJson(out, cache);

    out << ",\"lineCount\":" << Evaluation::Incremental::LINE_COUNT;

    out << ",\"blackRows\":[";

    for (int y = 0; y < SIZE; ++y) {
        if (y)
            out << ',';
        out << game.blackRows()[y];
    }

    out << "],\"whiteRows\":[";

    for (int y = 0; y < SIZE; ++y) {
        if (y)
            out << ',';
        out << game.whiteRows()[y];
    }

    out << "],\"cells\":[";

    for (int y = 0; y < SIZE; ++y) {
        for (int x = 0; x < SIZE; ++x) {
            const int index = y * SIZE + x;

            if (onlyIndex >= 0 && index != onlyIndex)
                continue;

            const int stone = game.cell(x, y);

            if (onlyIndex < 0 && index)
                out << ',';

            out << "{\"x\":" << x << ",\"y\":" << y << ",\"stone\":" << stone
                << ",\"rank\":" << ranks[index] << ",\"blackKey\":\"" << hex(keys[index][1]) << '"'
                << ",\"whiteKey\":\"" << hex(keys[index][2]) << '"' << ",\"contribution\":\""
                << hex(keys[index][stone]) << '"';

            Game next = game;
            UndoState undo;

            const bool legal = !game.winner && stone == 0 && next.apply({x, y}, player, undo);

            out << ",\"legal\":" << (legal ? "true" : "false");

            if (legal) {
                Evaluation::EvaluationUndoState cacheUndo;

                cache.apply(next, undo.changes, player, cacheUndo);

                const auto incrementalHash = Zobrist::nextHash(hash, next, undo);

                if (incrementalHash != Zobrist::hash(next, 3 - player))
                    throw std::logic_error("Inspection hash mismatch");
                out << ",\"afterHash\":\"" << hex(Zobrist::hash(next, 3 - player)) << '"'
                    << ",\"winner\":" << next.winner
                    << ",\"capturedCount\":" << next.captures[player] - game.captures[player];

                if (!next.winner) {
                    const int full = Evaluation::score(next, player);

                    const int dynamic = Evaluation::score(next, player, behavior);

                    if (cache.score(next, player) != full ||
                        cache.score(next, player, behavior) != dynamic)
                        throw std::logic_error("Inspection evaluation mismatch");

                    out << ",\"staticScore\":" << full << ",\"dynamicScore\":" << dynamic;
                } else {
                    out << ",\"staticScore\":null"
                        << ",\"dynamicScore\":null";
                }

                out << ",\"captured\":[";

                bool first = true;

                for (int cy = 0; cy < SIZE; ++cy) {
                    for (int cx = 0; cx < SIZE; ++cx) {
                        if (game.cell(cx, cy) != 0 && next.cell(cx, cy) == 0) {
                            if (!first)
                                out << ',';

                            first = false;

                            out << '[' << cx << ',' << cy << ']';
                        }
                    }
                }

                out << ']';

                out << ",\"incrementalHash\":\"" << hex(incrementalHash) << '"'
                    << ",\"changedCells\":" << static_cast<int>(undo.changes.count)
                    << ",\"changedLines\":[";

                for (int i = 0; i < cacheUndo.count; ++i) {
                    if (i)
                        out << ',';

                    const auto& saved = cacheUndo.lines[i];
                    const int id = saved.id;
                    const auto line = Evaluation::Incremental::inspectLine(id);

                    out << "{\"id\":" << id << ",\"x\":" << line[0] << ",\"y\":" << line[1]
                        << ",\"dx\":" << line[2] << ",\"dy\":" << line[3]
                        << ",\"length\":" << line[4] << ",\"beforeCode\":" << saved.code
                        << ",\"afterCode\":" << cache.inspectCode(id) << '}';
                }

                out << "],\"features\":";

                featuresJson(out, cache);

                cache.undo(cacheUndo);
                next.undo(undo);

                const auto restoredHash = Zobrist::hash(next, player);

                const bool restored =
                    next.sameState(game) && cache.sameState(initialCache) && restoredHash == hash;

                if (!restored)
                    throw std::logic_error("Inspection restoration mismatch");

                out << ",\"restoredHash\":\"" << hex(restoredHash) << '"' << ",\"restored\":true";
            }

            out << '}';
        }
    }

    out << "]}";

    return out.str();
}

} // namespace Inspector
