#include "diagnostics/Benchmark.hpp"
#include "parallel/Affinity.hpp"
#include "parallel/ParallelConfig.hpp"
#include "diagnostics/Reports.hpp"
#include "app/Options.hpp"
#include "protocol/Protocol.hpp"
#include "search/Search.hpp"
#include "web/Web.hpp"

#include <exception>
#include <iostream>

int main(int argc, char** argv) {
    using namespace GomokuApp;

    try {
        Options options = arguments(argc, argv);

        GomokuParallel::configuration = options.parallel;
        if (!options.parallel.affinity.empty())
            (void)GomokuParallel::requestedAffinity(options.parallel.threads);

        GomokuDiagnostics::rootReporter =
            options.diagnostics.lmrStats ? &GomokuDiagnostics::reportLmr : nullptr;

        // Les benchmarks et tests restent en profondeur fixe.
        // Les autres modes utilisent le budget si demande.
        // Budget web par defaut avec marge de securite.
        const int effectiveBudgetMs =
            (options.web && !options.timeMsProvided) ? 470 : options.timeMs;

        Search::setDefaultBudgetMs(
            (options.diagnostics.bench || options.referee) ? 0 : effectiveBudgetMs);

        if (options.engine)
            engineProtocol(options.depth, options.diagnostics.tree);
        else if (options.referee)
            refereeProtocol();
        else if (options.web)
            runWeb(options.port);
        else if (options.diagnostics.bench)
            benchmark(options);

    } catch (const std::exception& e) {
        std::cerr << "Erreur: " << e.what() << '\n';
        return 1;
    }

    return 0;
}
