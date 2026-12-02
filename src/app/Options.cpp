#include "app/Options.hpp"
#include <string>

#include <cstdlib>
#include <iostream>
#include <stdexcept>

namespace GomokuApp {

namespace {

void help() {
    std::cout << "Usage: ./Gomoku [options]\n"
              << "\n"
              << "Modes:\n"
              << "  --engine        Protocole moteur\n"
              << "  --referee       Protocole arbitre\n"
              << "  --web           Interface web\n"
              << "  --bench         Benchmark a profondeur fixe\n"
              << "\n"
              << "Configuration:\n"
              << "  --depth N       Profondeur maximale (1-10)\n"
              << "  --threads N     Workers Lazy SMP (1-20)\n"
              << "  --affinity LIST Affinite CPU (ex: 0,1,2,3)\n"
              << "  --time-ms N     Budget par coup (0-60000 ms)\n"
              << "  --port N        Port HTTP (8080 par defaut)\n"
              << "  --runs N        Repetitions du benchmark\n"
              << "\n"
              << "Diagnostic:\n"
              << "  --profile       Profilage des calculs\n"
              << "  --tree          Statistiques de recherche\n"
              << "  --lmr-stats     Statistiques LMR et PVS\n"
              << "  --profile --tree : profilage detaille\n"
              << "  --help          Afficher cette aide\n"
              << "\n"
              << "Budget 0 : recherche a profondeur fixe.\n"
              << "Budget web par defaut : 470 ms.\n"
              << "Sans mode explicite : interface web.\n";
}

int parseInteger(const std::string& value) {
    std::size_t consumed = 0;
    const int number = std::stoi(value, &consumed);

    if (consumed != value.size())
        throw std::runtime_error("Entier invalide: " + value);

    return number;
}

} // namespace

Options arguments(int argc, char** argv) {
    Options options;

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];

        if (arg == "--help") {
            help();
            std::exit(0);
        } else if (arg == "--bench") {
            options.diagnostics.bench = true;
        } else if (arg == "--profile") {
            options.diagnostics.profile = true;
        } else if (arg == "--tree") {
            options.diagnostics.tree = true;
        } else if (arg == "--lmr-stats") {
            options.diagnostics.lmrStats = true;
        } else if (arg == "--threads" && i + 1 < argc) {
            const std::string value = argv[++i];
            std::size_t used = 0;
            const int count = std::stoi(value, &used);

            if (used != value.size() || count < 1 || count > 20)
                throw std::invalid_argument("Threads must be 1..20");

            options.parallel.threads = static_cast<unsigned>(count);
        } else if (arg == "--affinity" && i + 1 < argc) {
            options.parallel.affinity = argv[++i];

            if (options.parallel.affinity.empty())
                throw std::invalid_argument("Empty affinity list");
        } else if (arg == "--engine") {
            options.engine = true;
        } else if (arg == "--referee") {
            options.referee = true;
        } else if (arg == "--web") {
            options.web = true;
        } else if (arg == "--port" && i + 1 < argc) {
            options.port = parseInteger(argv[++i]);
        } else if (arg == "--depth" && i + 1 < argc) {
            options.depth = parseInteger(argv[++i]);
        } else if (arg == "--time-ms" && i + 1 < argc) {
            options.timeMs = parseInteger(argv[++i]);
            options.timeMsProvided = true;
        } else if (arg == "--runs" && i + 1 < argc) {
            options.diagnostics.runs = parseInteger(argv[++i]);
        } else {
            throw std::runtime_error("Argument incorrect: " + arg);
        }
    }

    const int exclusiveModes = static_cast<int>(options.engine) +
                               static_cast<int>(options.referee) + static_cast<int>(options.web) +
                               static_cast<int>(options.diagnostics.bench);

    if (exclusiveModes > 1)
        throw std::runtime_error("Modes incompatibles");

    if (options.port < 1 || options.port > 65535)
        throw std::runtime_error("Port hors limites (1-65535)");

    if (options.depth < 1 || options.timeMs < 0 || options.timeMs > 60000 || options.depth > 10 ||
        options.diagnostics.runs < 1)
        throw std::runtime_error("Option hors limites");

    if (!options.engine && !options.referee && !options.diagnostics.bench)
        options.web = true;

    return options;
}

} // namespace GomokuApp
