#include "game/Game.hpp"
#include "game/ScopedMove.hpp"
#include "evaluation/Evaluation.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <iostream>
#include <random>

using Evaluation::Incremental;
using Evaluation::EvaluationUndoState;

static std::uint64_t comparisons = 0;
static std::uint64_t quietMoves = 0;
static std::uint64_t captureMoves = 0;
static std::uint64_t savedLines = 0;
static int maximumLines = 0;
static int maximumChanges = 0;

static void require(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(1);
    }
}

static void compare(Game& game, Incremental& cache, Move move, int player) {
    const Game parent = game;
    const Incremental parentCache = cache;

    {
        ScopedMove transition(game, move, player);

        if (transition) {
            const auto& changes = transition.changes();

            Incremental reference = parentCache;

            reference.update(game, changes, nullptr, player);

            const Incremental rebuilt(game);

            EvaluationUndoState state;

            cache.apply(game, changes, player, state);

            require(state.active, "inactive evaluation undo state");

            require(cache.sameState(reference), "apply differs from reference update");

            require(cache.sameState(rebuilt), "apply differs from rebuilt cache");

            require(state.count >= 4 && state.count <= changes.count * 4,
                    "invalid saved line count");

            std::array<bool, Incremental::LINE_COUNT> seen{};

            for (int i = 0; i < state.count; ++i) {
                int id = state.lines[i].id;

                require(id < Incremental::LINE_COUNT, "invalid saved line id");

                require(!seen[id], "duplicate saved line");

                seen[id] = true;
            }

            for (int side = 1; side <= 2; ++side) {
                require(cache.score(game, side) == reference.score(game, side),
                        "incremental score mismatch");

                require(cache.score(game, side) == Evaluation::score(game, side),
                        "full evaluation score mismatch");
            }

            if (changes.count == 1) {
                require(state.count == 4, "quiet move must save four lines");

                ++quietMoves;
            } else {
                ++captureMoves;
            }

            savedLines += state.count;

            maximumLines = std::max(maximumLines, state.count);

            maximumChanges = std::max(maximumChanges, static_cast<int>(changes.count));

            // Une sauvegarde active ne peut pas
            // etre reutilisee avant restauration.
            bool rejected = false;

            try {
                cache.apply(game, changes, player, state);
            } catch (const std::logic_error&) {
                rejected = true;
            }

            require(rejected, "active evaluation state reused");

            require(cache.sameState(rebuilt), "active reuse modified cache");

            cache.undo(state);

            require(!state.active && state.count == 0, "undo state not reset");

            require(cache.sameState(parentCache), "cache restoration mismatch");

            // Un second undo doit etre sans effet.
            cache.undo(state);

            require(cache.sameState(parentCache), "inactive undo modified cache");

            ++comparisons;
        }
    }

    require(game.sameState(parent), "game restoration mismatch");

    require(cache.sameState(parentCache), "parent cache modified");
}

static void nestedTest(Game& game, Incremental& cache, std::mt19937& rng, int player, int depth) {
    if (depth == 0 || game.winner != 0)
        return;

    const Game parent = game;
    const Incremental parentCache = cache;

    for (int attempt = 0; attempt < 100; ++attempt) {
        Move move{static_cast<int>(rng() % Game::SIZE), static_cast<int>(rng() % Game::SIZE)};

        {
            ScopedMove transition(game, move, player);

            if (!transition)
                continue;

            EvaluationUndoState state;

            cache.apply(game, transition.changes(), player, state);

            require(cache.sameState(Incremental(game)), "nested apply mismatch");

            nestedTest(game, cache, rng, 3 - player, depth - 1);

            require(cache.sameState(Incremental(game)), "nested child restoration mismatch");

            cache.undo(state);

            require(cache.sameState(parentCache), "nested parent cache mismatch");

            ++comparisons;
        }

        require(game.sameState(parent), "nested game restoration mismatch");

        break;
    }
}

static void invalidTransitionTest() {
    Game game;
    Incremental cache(game);

    const Incremental original = cache;

    EvaluationUndoState state;

    MoveChanges changes;

    // Nombre de modifications invalide.
    changes.count = 0;

    bool rejected = false;

    try {
        cache.apply(game, changes, 1, state);
    } catch (const std::logic_error&) {
        rejected = true;
    }

    require(rejected, "empty transition accepted");
    require(!state.active, "invalid state activated");
    require(cache.sameState(original), "cache mutated");

    // Coordonnee invalide.
    changes.count = 1;
    changes.cells[0] = Move{-1, 9};

    rejected = false;

    try {
        cache.apply(game, changes, 1, state);
    } catch (const std::logic_error&) {
        rejected = true;
    }

    require(rejected, "invalid cell accepted");
    require(!state.active, "invalid cell activated state");
    require(cache.sameState(original), "cache mutated");

    // Joueur invalide.
    changes.cells[0] = Move{9, 9};

    rejected = false;

    try {
        cache.apply(game, changes, 3, state);
    } catch (const std::logic_error&) {
        rejected = true;
    }

    require(rejected, "invalid player accepted");
    require(!state.active, "invalid player activated state");
    require(cache.sameState(original), "cache mutated");

    std::cout << "INVALID_TRANSITIONS=PASS\n";
}

int main() {
    // Plateau vide.
    {
        Game game;
        Incremental cache(game);

        compare(game, cache, {9, 9}, 1);
        compare(game, cache, {0, 0}, 2);
        compare(game, cache, {18, 18}, 1);
        compare(game, cache, {18, 0}, 2);
    }

    // Captures dans les huit directions.
    for (int player = 1; player <= 2; ++player) {
        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                if (dx == 0 && dy == 0)
                    continue;

                Game game;

                game.setCell(9 + dx, 9 + dy, 3 - player);

                game.setCell(9 + 2 * dx, 9 + 2 * dy, 3 - player);

                game.setCell(9 + 3 * dx, 9 + 3 * dy, player);

                Incremental cache(game);

                compare(game, cache, {9, 9}, player);
            }
        }
    }

    // Seize pierres capturees simultanement.
    for (int player = 1; player <= 2; ++player) {
        Game game;

        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                if (dx == 0 && dy == 0)
                    continue;

                game.setCell(9 + dx, 9 + dy, 3 - player);

                game.setCell(9 + 2 * dx, 9 + 2 * dy, 3 - player);

                game.setCell(9 + 3 * dx, 9 + 3 * dy, player);
            }
        }

        Incremental cache(game);

        compare(game, cache, {9, 9}, player);
    }

    require(maximumChanges == 17, "maximum capture scenario not tested");

    // Cinq cassable puis victoire terminale.
    {
        Game game;

        for (int x = 5; x <= 8; ++x)
            game.setCell(x, 9, 1);

        game.setCell(7, 10, 1);
        game.setCell(7, 11, 2);

        Incremental cache(game);

        compare(game, cache, {9, 9}, 1);

        game.setCell(7, 11, 0);

        Incremental terminalCache(game);

        compare(game, terminalCache, {9, 9}, 1);
    }

    std::mt19937 rng(120201);

    // Parties aleatoires avec verification de
    // plusieurs candidats par position.
    for (int run = 0; run < 32; ++run) {
        Game game;
        Incremental cache(game);

        int player = 1;

        for (int ply = 0; ply < 100 && game.winner == 0; ++ply) {

            for (int probe = 0; probe < 4; ++probe) {
                Move move{3 + static_cast<int>(rng() % 13), 3 + static_cast<int>(rng() % 13)};

                compare(game, cache, move, player);
            }

            bool accepted = false;

            for (int attempt = 0; attempt < 500; ++attempt) {

                Move move{2 + static_cast<int>(rng() % 15), 2 + static_cast<int>(rng() % 15)};

                MoveChanges changes;

                if (!game.play(move, player, &changes))
                    continue;

                // Faire progresser la partie avec
                // la methode de reference.
                cache.update(game, changes, nullptr, player);

                require(cache.sameState(Incremental(game)), "random progression mismatch");

                player = 3 - player;
                accepted = true;
                break;
            }

            if (!accepted)
                break;
        }
    }

    // Transitions imbriquees sur 48 niveaux.
    for (int run = 0; run < 32; ++run) {
        Game game;
        Incremental cache(game);

        const Incremental initial = cache;

        nestedTest(game, cache, rng, 1, 48);

        require(game.sameState(Game{}), "nested initial game mismatch");

        require(cache.sameState(initial), "nested initial cache mismatch");
    }

    invalidTransitionTest();

    std::cout << "CACHE_BYTES=" << sizeof(Incremental) << '\n'
              << "SAVED_LINE_BYTES=" << sizeof(Evaluation::SavedLine) << '\n'
              << "EVALUATION_UNDO_BYTES=" << sizeof(EvaluationUndoState) << '\n'
              << "EVALUATION_COMPARISONS=" << comparisons << '\n'
              << "QUIET_MOVES=" << quietMoves << '\n'
              << "CAPTURE_MOVES=" << captureMoves << '\n'
              << "SAVED_LINES_TOTAL=" << savedLines << '\n'
              << "SAVED_LINES_MEAN="
              << static_cast<double>(savedLines) / (quietMoves + captureMoves) << '\n'
              << "SAVED_LINES_MAX=" << maximumLines << '\n'
              << "MAX_CHANGES=" << maximumChanges << '\n'
              << "NESTED_RESTORATION=PASS\n"
              << "EVALUATION_UNDO_DIFFERENTIAL=PASS\n";
}
