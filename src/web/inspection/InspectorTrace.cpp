#include "web/inspection/InspectorTrace.hpp"
#include "game/Game.hpp"
#include "memory/Transposition.hpp"
#include <cstddef>
#include "web/inspection/Inspector.hpp"
#include "diagnostics/SearchTrace.hpp"

#include <ostream>

namespace Inspector {

namespace {

const char* boolean(bool value) {
    return value ? "true" : "false";
}

const char* boundName(TranspositionTable::Bound bound) {
    switch (bound) {
    case TranspositionTable::Bound::Exact:
        return "EXACT";
    case TranspositionTable::Bound::Lower:
        return "LOWER";
    case TranspositionTable::Bound::Upper:
        return "UPPER";
    }

    return "UNKNOWN";
}

void moveJson(std::ostream& out, Move move) {
    out << '[' << move.x << ',' << move.y << ']';
}

} // namespace

void traceJson(std::ostream& out, const SearchTrace& trace) {
    out << "{\"ttAvailable\":" << boolean(trace.ttAvailable)
        << ",\"selectedWorker\":" << trace.selectedWorker << ",\"root\":[";

    for (std::size_t i = 0; i < trace.root.size(); ++i) {
        if (i)
            out << ',';

        const auto& r = trace.root[i];

        out << "{\"x\":" << r.move.x << ",\"y\":" << r.move.y << ",\"rank\":" << i + 1
            << ",\"eligible\":" << boolean(r.eligible) << ",\"attempted\":" << boolean(r.attempted)
            << ",\"legal\":" << boolean(r.legal) << ",\"evaluated\":" << boolean(r.evaluated)
            << ",\"scout\":" << boolean(r.scout) << ",\"researched\":" << boolean(r.researched)
            << ",\"alpha\":" << r.alpha << ",\"beta\":" << r.beta << ",\"score\":" << r.score
            << ",\"childHash\":\"" << hex(r.childHash) << '"' << ",\"branch\":{"
            << "\"nodes\":" << r.branch.nodes << ",\"evaluations\":" << r.branch.evaluations
            << ",\"expanded\":" << r.branch.expanded << ",\"generated\":" << r.branch.generated
            << ",\"cutoffs\":" << r.branch.cutoffs << ",\"ttProbes\":" << r.branch.ttProbes
            << ",\"ttHits\":" << r.branch.ttHits << ",\"ttCutoffs\":" << r.branch.ttCutoffs
            << ",\"ttStores\":" << r.branch.ttStores
            << ",\"lmrConsidered\":" << r.branch.lmrConsidered
            << ",\"lmrProtected\":" << r.branch.lmrProtected
            << ",\"lmrReductions\":" << r.branch.lmrReductions
            << ",\"lmrReducedPlies\":" << r.branch.lmrReducedPlies
            << ",\"lmrResearches\":" << r.branch.lmrResearches
            << ",\"lmrFailLows\":" << r.branch.lmrFailLows
            << ",\"pvsScouts\":" << r.branch.pvsScouts
            << ",\"pvsResearches\":" << r.branch.pvsResearches << "},\"tt\":";

        if (r.tt) {
            const auto& entry = *r.tt;

            out << "{\"key\":\"" << hex(entry.key) << '"'
                << ",\"depth\":" << static_cast<int>(entry.depth) << ",\"score\":" << entry.score
                << ",\"bound\":\"" << boundName(entry.bound) << '"' << ",\"bestMove\":";

            moveJson(out, entry.bestMove);

            out << '}';
        } else {
            out << "null";
        }

        out << '}';
    }

    out << "],\"iterations\":[";

    for (std::size_t i = 0; i < trace.iterations.size(); ++i) {
        if (i)
            out << ',';

        const auto& item = trace.iterations[i];

        out << "{\"depth\":" << item.depth << ",\"score\":" << item.score
            << ",\"nodes\":" << item.nodes << ",\"ms\":" << item.milliseconds << ",\"move\":";

        moveJson(out, item.move);

        out << ",\"proof\":";

        moveJson(out, item.proof);

        out << ",\"forkProof\":" << boolean(item.forkProof) << '}';
    }

    out << "],\"workers\":[";

    for (std::size_t i = 0; i < trace.workers.size(); ++i) {
        if (i)
            out << ',';

        const auto& worker = trace.workers[i];

        out << "{\"id\":" << worker.id << ",\"depth\":" << worker.depth
            << ",\"score\":" << worker.score << ",\"nodes\":" << worker.nodes
            << ",\"ms\":" << worker.milliseconds << ",\"cancelled\":" << boolean(worker.cancelled)
            << ",\"cooperativeStop\":" << boolean(worker.cooperativeStop)
            << ",\"timedOut\":" << boolean(worker.timedOut) << ",\"move\":";

        moveJson(out, worker.move);

        out << '}';
    }

    out << "],\"history\":[null";

    for (int player = 1; player <= 2; ++player) {
        out << ",[";

        for (int i = 0; i < SearchTrace::CELLS; ++i) {
            if (i)
                out << ',';
            out << trace.history[player][i];
        }

        out << ']';
    }

    out << "],\"killers\":[";

    for (std::size_t ply = 0; ply < trace.killers.size(); ++ply) {
        if (ply)
            out << ',';

        out << '[';

        moveJson(out, trace.killers[ply][0]);

        out << ',';

        moveJson(out, trace.killers[ply][1]);

        out << ']';
    }

    out << "],\"ttLine\":[";

    for (std::size_t i = 0; i < trace.ttLine.size(); ++i) {
        if (i)
            out << ',';

        moveJson(out, trace.ttLine[i]);
    }

    out << "]}";
}

} // namespace Inspector
