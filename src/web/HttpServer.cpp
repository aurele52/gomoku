#include "web/Web.hpp"
#include "web/WebGame.hpp"
#include <cstddef>
#include <sys/types.h>
#include "web/Routes.hpp"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#include <csignal>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>

using GomokuWeb::WebGame;
using GomokuWeb::Response;
using GomokuWeb::handle;

namespace {

void sendAll(int fd, const std::string& data) {
    std::size_t pos = 0;
    while (pos < data.size()) {
        const ssize_t sent = ::send(fd, data.data() + pos, data.size() - pos, 0);
        if (sent <= 0)
            return;
        pos += static_cast<std::size_t>(sent);
    }
}

void serveClient(int fd, WebGame& app) {
    std::string input;
    char buffer[4096];
    while (input.find("\r\n\r\n") == std::string::npos && input.size() < 16384) {
        const ssize_t received = ::recv(fd, buffer, sizeof(buffer), 0);
        if (received <= 0)
            return;
        input.append(buffer, static_cast<std::size_t>(received));
    }
    std::istringstream request(input.substr(0, input.find("\r\n")));
    std::string method, url, version;
    Response result;
    const auto headerEnd = input.find("\r\n\r\n");

    if (headerEnd == std::string::npos || headerEnd + 4 > 16384 ||
        !(request >> method >> url >> version) || url.size() > 2048) {
        result = {400, "text/plain; charset=utf-8", "Requete invalide"};
    } else {
        result = handle(app, method, url);
    }
    const std::string reason = result.code == 200   ? "OK"
                               : result.code == 400 ? "Bad Request"
                                                    : "Not Found";
    std::ostringstream headers;
    headers << "HTTP/1.1 " << result.code << ' ' << reason << "\r\n"
            << "Content-Type: " << result.type << "\r\n"
            << "Content-Length: " << result.body.size() << "\r\n"
            << "Cache-Control: no-store\r\n"
            << "X-Content-Type-Options: nosniff\r\n"
            << "Connection: close\r\n\r\n";
    sendAll(fd, headers.str());
    sendAll(fd, result.body);
}
} // namespace

void runWeb(int port) {
    if (port < 1024 || port > 65535)
        throw std::runtime_error("Port invalide (1024-65535)");
    std::signal(SIGPIPE, SIG_IGN);
    int server = ::socket(AF_INET, SOCK_STREAM, 0);
    if (server < 0)
        throw std::runtime_error("Impossible de creer le socket");
    int yes = 1;
    ::setsockopt(server, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(static_cast<unsigned short>(port));
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (::bind(server, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0 ||
        ::listen(server, 16) != 0) {
        ::close(server);
        throw std::runtime_error("Impossible d'ouvrir le port : deja utilise ?");
    }
    std::cout << "Gomoku web : http://127.0.0.1:" << port << "\nCtrl+C pour arreter.\n"
              << std::flush;
    WebGame app;
    while (true) {
        int client = ::accept(server, nullptr, nullptr);
        if (client < 0)
            continue;

        const timeval timeout{2, 0};

        if (::setsockopt(client, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) != 0 ||
            ::setsockopt(client, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout)) != 0) {
            ::close(client);
            continue;
        }

        try {
            serveClient(client, app);
        } catch (...) {
            ::close(client);
            ::close(server);
            throw;
        }

        ::close(client);
    }
}
