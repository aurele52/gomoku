#pragma once

#include "web/WebGame.hpp"

#include <string>

namespace GomokuWeb {

struct Response {
    int code = 200;
    std::string type = "application/json; charset=utf-8";
    std::string body;
};

Response handle(WebGame& app, const std::string& method, std::string path);

} // namespace GomokuWeb
