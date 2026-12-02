#include "web/WebGame.hpp"
#include "diagnostics/SearchTrace.hpp"
#include "search/Search.hpp"
#include <cstddef>
#include <optional>
#include <ratio>
#include <string>
#include "memory/Zobrist.hpp"

#include <chrono>
#include <stdexcept>
#include <utility>

namespace GomokuWeb {

int WebGame::player() const {
    return game.turns % 2 == 0 ? 1 : 2;
}

void WebGame::reset(const std::string& newMode, int newDepth) {
    if (newMode != "human-ai" && newMode != "human-human" && newMode != "ai-ai") {
        throw std::runtime_error("Mode inconnu");
    }
    if (newDepth < 1 || newDepth > 10) {
        throw std::runtime_error("Profondeur entre 1 et 10 requise");
    }
    mode = newMode;
    game = Game{};
    history.clear();
    behavior = {};
    depth = newDepth;
    lastInspection.reset();
    hasSearch = false;
    hint = {-1, -1};
}

void WebGame::move(Move move) {
    const int current = player();
    Game next = game;

    if (!next.play(move, current))
        throw std::runtime_error("Coup interdit ou partie terminee");

    history.push_back({move, current});
    behavior.observe(next, move, current, game.captures[current]);
    game = next;
    hint = {-1, -1};
}

void WebGame::compute(bool apply, bool trace) {
    if (game.winner != 0) {
        throw std::runtime_error("La partie est terminee");
    }
    const auto started = std::chrono::steady_clock::now();

    std::optional<SearchTrace> inspection;

    if (trace)
        inspection.emplace();

    {
        Search search(depth);
        search.setBehaviorProfile(behavior.profile());

        if (inspection)
            search.setInspection(&*inspection);

        lastSearch = search.bestMove(game, player());
    }

    lastInspection = std::move(inspection);

    lastSearch.milliseconds =
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started)
            .count();
    lastSearchHash = Zobrist::hash(game, player());
    lastSearchTurn = game.turns;
    lastSearchPlayer = player();
    hasSearch = true;
    if (lastSearch.move.x < 0) {
        throw std::runtime_error("Aucun coup trouve par l'IA");
    }
    if (apply) {
        move(lastSearch.move);
    } else {
        hint = lastSearch.move;
    }
}

WebGame WebGame::replay(std::size_t count) const {
    if (count > history.size())
        throw std::runtime_error("Coup de relecture invalide");

    WebGame restored;
    restored.reset(mode, depth);
    restored.history.reserve(count);

    for (std::size_t i = 0; i < count; ++i)
        restored.move(history[i].move);

    return restored;
}

void WebGame::undo() {
    if (history.empty())
        return;

    const std::size_t count =
        mode == "human-ai" && history.size() >= 2 && history.back().player == 2 ? 2 : 1;

    *this = replay(history.size() - count);
}

WebGame WebGame::fromMoves(const std::string& newMode, int newDepth, int count,
                           const std::string& encoded) {
    if (count < 0 || count > MAX_MOVES || encoded.size() != static_cast<std::size_t>(count) * 4)
        throw std::runtime_error("Historique invalide");

    for (char c : encoded)
        if (c < '0' || c > '9')
            throw std::runtime_error("Coordonnees invalides");

    WebGame restored;
    restored.reset(newMode, newDepth);
    restored.history.reserve(count);

    for (std::size_t i = 0; i < encoded.size(); i += 4) {
        const int x = (encoded[i] - '0') * 10 + encoded[i + 1] - '0';

        const int y = (encoded[i + 2] - '0') * 10 + encoded[i + 3] - '0';

        restored.move({x, y});
    }

    return restored;
}

} // namespace GomokuWeb
