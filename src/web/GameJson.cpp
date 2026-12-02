#include "web/WebGame.hpp"
#include <cstddef>
#include <string>
#include "web/inspection/Inspector.hpp"
#include "web/inspection/InspectorTrace.hpp"

#include <sstream>

namespace GomokuWeb {

std::string WebGame::json() const {
    std::ostringstream out;
    out << "{\"mode\":\"" << mode << "\",\"depth\":" << depth << ",\"player\":" << player()
        << ",\"winner\":" << game.winner << ",\"turns\":" << game.turns << ",\"captures\":[0,"
        << game.captures[1] << ',' << game.captures[2] << ']' << ",\"board\":[";
    for (int y = 0; y < Game::SIZE; ++y) {
        if (y)
            out << ',';
        out << '"';
        for (int x = 0; x < Game::SIZE; ++x)
            out << static_cast<int>(game.cell(x, y));
        out << '"';
    }
    out << "],\"history\":[";
    for (std::size_t i = 0; i < history.size(); ++i) {
        if (i)
            out << ',';
        out << "{\"x\":" << history[i].move.x << ",\"y\":" << history[i].move.y
            << ",\"player\":" << history[i].player << '}';
    }
    out << "],\"hint\":";
    if (hint.x >= 0)
        out << "[" << hint.x << ',' << hint.y << ']';
    else
        out << "null";
    const auto profile = behavior.profile();

    out << ",\"behavior\":[null";

    for (int p = 1; p <= 2; ++p) {
        const auto& stats = behavior.stats(p);

        out << ",{\"moves\":" << stats.moves << ",\"alignments\":" << stats.alignmentMoves
            << ",\"captures\":" << stats.captureMoves
            << ",\"alignmentBoost\":" << profile.alignment[p]
            << ",\"captureBoost\":" << profile.capture[p] << '}';
    }

    out << ']';
    out << ",\"search\":";
    if (hasSearch) {
        out << "{\"score\":" << lastSearch.score << ",\"ms\":" << lastSearch.milliseconds
            << ",\"reachedDepth\":" << lastSearch.reachedDepth
            << ",\"maxPly\":" << lastSearch.stats.maxDepth
            << ",\"nodes\":" << lastSearch.stats.nodes
            << ",\"evaluations\":" << lastSearch.stats.evaluations
            << ",\"cutoffs\":" << lastSearch.stats.cutoffs << ",\"positionHash\":\""
            << Inspector::hex(lastSearchHash) << '"' << ",\"positionTurn\":" << lastSearchTurn
            << ",\"positionPlayer\":" << lastSearchPlayer;

        const auto& work = lastSearch.totalWork();

        out << ",\"work\":{"
            << "\"nodes\":" << work.nodes << ",\"evaluations\":" << work.evaluations
            << ",\"generated\":" << work.generated << ",\"expanded\":" << work.expanded
            << ",\"cutoffs\":" << work.cutoffs << ",\"rootMoves\":" << work.rootMoves
            << ",\"ttProbes\":" << work.ttProbes << ",\"ttHits\":" << work.ttHits
            << ",\"ttCutoffs\":" << work.ttCutoffs << ",\"ttStores\":" << work.ttStores
            << ",\"lmrReductions\":" << work.lmrReductions
            << ",\"lmrResearches\":" << work.lmrResearches
            << ",\"lmrProtected\":" << work.lmrProtected
            << ",\"lmrReducedPlies\":" << work.lmrReducedPlies
            << ",\"pvsScouts\":" << work.pvsScouts << ",\"pvsResearches\":" << work.pvsResearches
            << ",\"rootPvPromotions\":" << work.rootPvPromotions
            << ",\"rootThreatProbes\":" << work.rootThreatProbes
            << ",\"rootForcedWins\":" << work.rootForcedWins
            << ",\"tacticalProbes\":" << work.tacticalProbes << '}';

        if (lastInspection) {
            out << ",\"trace\":";
            Inspector::traceJson(out, *lastInspection);
        }

        out << '}';
    } else
        out << "null";
    out << '}';
    return out.str();
}

} // namespace GomokuWeb
