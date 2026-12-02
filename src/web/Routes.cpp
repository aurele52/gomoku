#include "web/Routes.hpp"
#include "web/WebGame.hpp"
#include <cstddef>
#include <exception>
#include <ios>
#include "web/inspection/Inspector.hpp"

#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>

namespace GomokuWeb {

namespace {

std::string parameter(const std::string& query, const std::string& name) {
    std::size_t pos = 0;
    while (pos < query.size()) {
        std::size_t end = query.find('&', pos);
        if (end == std::string::npos)
            end = query.size();
        const std::string part = query.substr(pos, end - pos);
        auto equals = part.find('=');
        if (equals != std::string::npos && part.substr(0, equals) == name) {
            return part.substr(equals + 1);
        }
        pos = end + 1;
    }
    return "";
}

int number(const std::string& query, const std::string& key, int fallback) {
    std::string raw = parameter(query, key);
    if (raw.empty())
        return fallback;
    std::size_t used = 0;
    int value = std::stoi(raw, &used);
    if (used != raw.size())
        throw std::runtime_error("Entier invalide : " + key);
    return value;
}

} // namespace

Response handle(WebGame& app, const std::string& method, std::string path) {
    std::string query;
    auto question = path.find('?');
    if (question != std::string::npos) {
        query = path.substr(question + 1);
        path.resize(question);
    }
    if (method == "GET") {
        struct Asset {
            const char* path;
            const char* type;
        };

        static constexpr Asset assets[] = {
            {"/js/inspection/controller.js", "application/javascript; charset=utf-8"},
            {"/js/inspection/overlays.js", "application/javascript; charset=utf-8"},
            {"/js/inspection/details.js", "application/javascript; charset=utf-8"},
            {"/js/inspection/tooltip.js", "application/javascript; charset=utf-8"},
            {"/js/inspection/descriptions.js", "application/javascript; charset=utf-8"},
            {"/js/inspection/menu.js", "application/javascript; charset=utf-8"},
            {"/js/inspection/last-move.js", "application/javascript; charset=utf-8"},
            {"/js/inspection/search.js", "application/javascript; charset=utf-8"},
            {"/js/app.js", "application/javascript; charset=utf-8"},
            {"/css/main.css", "text/css; charset=utf-8"},
            {"/css/architecture.css", "text/css; charset=utf-8"},
        };

        for (const auto& asset : assets) {
            if (path != asset.path)
                continue;

            std::ifstream file("web" + path, std::ios::binary);

            if (!file)
                return {404, "text/plain; charset=utf-8", "Ressource introuvable"};

            std::ostringstream content;
            content << file.rdbuf();

            return {200, asset.type, content.str()};
        }
    }

    if (method == "GET" && path == "/architecture") {
        std::ifstream file("web/architecture.html", std::ios::binary);

        if (!file)
            return {404, "text/plain", "Documentation introuvable"};

        std::ostringstream content;
        content << file.rdbuf();

        return {200, "text/html; charset=utf-8", content.str()};
    }

    if (method == "GET" && path == "/") {
        std::ifstream html("web/index.html", std::ios::binary);
        if (!html)
            return {404, "text/plain; charset=utf-8",
                    "web/index.html introuvable : lancer depuis la racine du projet"};
        std::ostringstream content;
        content << html.rdbuf();
        return {200, "text/html; charset=utf-8", content.str()};
    }

    if (method == "GET" && path == "/api/state")
        return {200, "application/json; charset=utf-8", app.json()};
    if (method != "POST")
        return {404, "application/json; charset=utf-8", "{\"error\":\"Route inconnue\"}"};

    try {
        if (path == "/api/new") {
            auto mode = parameter(query, "mode");
            app.reset(mode, number(query, "depth", WebGame::DEFAULT_DEPTH));
        } else if (path == "/api/move") {
            if (app.mode == "ai-ai" || (app.mode == "human-ai" && app.player() != 1))
                throw std::runtime_error("Ce n'est pas le tour de l'humain");
            app.move({number(query, "x", -1), number(query, "y", -1)});
        } else if (path == "/api/step") {
            if (app.mode == "human-human" || (app.mode == "human-ai" && app.player() != 2))
                throw std::runtime_error("Ce n'est pas le tour de l'IA");
            app.compute(true, number(query, "trace", 0) == 1);
        } else if (path == "/api/hint") {
            app.compute(false, number(query, "trace", 0) == 1);
        } else if (path == "/api/undo") {
            app.undo();
        } else if (path == "/api/load") {
            app = WebGame::fromMoves(parameter(query, "mode"), number(query, "depth", -1),
                                     number(query, "count", -1), parameter(query, "moves"));
        } else if (path == "/api/inspect") {
            const int turn = number(query, "turn", -1);

            if (turn < 0)
                throw std::runtime_error("Position invalide");

            const WebGame inspected = app.replay(static_cast<std::size_t>(turn));

            return {200, "application/json; charset=utf-8",
                    Inspector::position(inspected.game, inspected.player(),
                                        inspected.behavior.profile(), inspected.json(),
                                        number(query, "cell", -1))};
        } else if (path == "/api/replay") {
            const int turn = number(query, "turn", -1);

            if (turn < 0)
                throw std::runtime_error("Coup de relecture invalide");

            return {200, "application/json; charset=utf-8",
                    app.replay(static_cast<std::size_t>(turn)).json()};
        } else {
            return {404, "application/json; charset=utf-8", "{\"error\":\"Route inconnue\"}"};
        }
        return {200, "application/json; charset=utf-8", app.json()};
    } catch (const std::exception& e) {
        // Les erreurs sont fixes ou issues de parametres internes, mais les encoder
        // est necessaire avant de les ajouter a une chaine JSON.
        std::string message;
        for (char c : std::string(e.what())) {
            if (c == '"' || c == '\\')
                message += '\\';
            if (static_cast<unsigned char>(c) < 32)
                continue;
            message += c;
        }
        return {400, "application/json; charset=utf-8", "{\"error\":\"" + message + "\"}"};
    }
}

} // namespace GomokuWeb
