#include "common/Assertions.hpp"
#include "game/Game.hpp"
#include "game/ScopedMove.hpp"
#include "evaluation/Evaluation.hpp"

#include <cassert>
#include <iostream>
#include <stdexcept>

using Evaluation::Incremental;
using Evaluation::ScopedEvaluation;

static void earlyReturn(Game& game, Incremental& cache) {
    ScopedMove move(game, {9, 9}, 1);

    require(static_cast<bool>(move), "early return move illegal");

    ScopedEvaluation evaluation(&cache);

    evaluation.materialize(game, move.changes(), 1);

    require(cache.sameState(Incremental(game)), "early return child mismatch");

    return;
}

int main() {
    Game game;
    Incremental cache(game);

    const Game originalGame = game;
    const Incremental originalCache = cache;

    TimingBucket timing{};

    // 1. Aucun changement si le cache n'est pas demande.
    {
        ScopedMove move(game, {9, 9}, 1);
        require(static_cast<bool>(move), "illegal move");

        ScopedEvaluation evaluation(&cache, &timing);

        require(!evaluation.materialized(), "unexpected materialization");

        require(cache.sameState(originalCache), "lazy cache modified");
    }

    require(timing.calls == 0, "undo of non-materialized cache");

    std::cout << "LAZY_SKIP=PASS\n";

    // 2. Une seule materialisation pour plusieurs
    // recherches du meme enfant.
    {
        ScopedMove move(game, {9, 9}, 1);
        require(static_cast<bool>(move), "illegal move");

        ScopedEvaluation evaluation(&cache, &timing);

        for (int i = 0; i < 5; ++i) {
            evaluation.materialize(game, move.changes(), 1);

            require(evaluation.materialized(), "cache not materialized");

            require(cache.sameState(Incremental(game)), "repeated materialization mismatch");
        }

        require(timing.calls == 0, "premature undo");
    }

    require(timing.calls == 1, "wrong undo count");

    require(cache.sameState(originalCache), "repeated materialization restoration");

    std::cout << "REPEATED_MATERIALIZATION=PASS\n";

    // 3. Transitions imbriquees.
    {
        ScopedMove first(game, {9, 9}, 1);
        require(static_cast<bool>(first), "illegal first");

        ScopedEvaluation firstEval(&cache, &timing);

        firstEval.materialize(game, first.changes(), 1);

        const Game parentGame = game;
        const Incremental parentCache = cache;

        {
            ScopedMove second(game, {10, 9}, 2);

            require(static_cast<bool>(second), "illegal second");

            ScopedEvaluation secondEval(&cache, &timing);

            secondEval.materialize(game, second.changes(), 2);

            require(cache.sameState(Incremental(game)), "nested child cache mismatch");
        }

        require(game.sameState(parentGame), "nested game mismatch");

        require(cache.sameState(parentCache), "nested cache mismatch");

        // Simuler une nouvelle recherche PVS/LMR.
        firstEval.materialize(game, first.changes(), 1);

        require(cache.sameState(parentCache), "parent rematerialization mismatch");
    }

    require(cache.sameState(originalCache), "nested initial cache mismatch");

    std::cout << "NESTED_RAII=PASS\n";

    // 4. Retour anticipe.
    earlyReturn(game, cache);

    require(game.sameState(originalGame), "early return game mismatch");

    require(cache.sameState(originalCache), "early return cache mismatch");

    std::cout << "EARLY_RETURN_RAII=PASS\n";

    // 5. Exception simulant une interruption
    // de recherche au milieu de plusieurs niveaux.
    bool caught = false;

    try {
        ScopedMove first(game, {9, 9}, 1);
        require(static_cast<bool>(first), "illegal first");

        ScopedEvaluation firstEval(&cache);

        firstEval.materialize(game, first.changes(), 1);

        ScopedMove second(game, {10, 9}, 2);

        require(static_cast<bool>(second), "illegal second");

        ScopedEvaluation secondEval(&cache);

        secondEval.materialize(game, second.changes(), 2);

        throw 42;
    } catch (int value) {
        caught = value == 42;
    }

    require(caught, "expected exception not caught");

    require(game.sameState(originalGame), "exception game restoration mismatch");

    require(cache.sameState(originalCache), "exception cache restoration mismatch");

    std::cout << "EXCEPTION_RAII=PASS\n";

    // 6. Mode sans evaluation incrementale.
    {
        ScopedMove move(game, {9, 9}, 1);
        require(static_cast<bool>(move), "illegal move");

        ScopedEvaluation evaluation(nullptr);

        evaluation.materialize(game, move.changes(), 1);

        require(!evaluation.materialized(), "null cache materialized");
    }

    std::cout << "NULL_CACHE=PASS\n";

    // 7. Exception pendant une demande invalide.
    {
        ScopedEvaluation evaluation(&cache);

        MoveChanges invalid;

        bool rejected = false;

        try {
            evaluation.materialize(game, invalid, 1);
        } catch (const std::logic_error&) {
            rejected = true;
        }

        require(rejected, "invalid transition accepted");

        require(!evaluation.materialized(), "invalid transition materialized");

        require(cache.sameState(originalCache), "invalid transition changed cache");
    }

    std::cout << "INVALID_MATERIALIZATION=PASS\n";

    // 8. Capture et restauration des lignes partagees.
    {
        Game captureGame;

        captureGame.setCell(10, 9, 2);
        captureGame.setCell(11, 9, 2);
        captureGame.setCell(12, 9, 1);

        Incremental captureCache(captureGame);

        const Game before = captureGame;
        const Incremental beforeCache = captureCache;

        {
            ScopedMove move(captureGame, {9, 9}, 1);

            require(static_cast<bool>(move), "illegal capture");

            require(move.changes().count == 3, "capture not performed");

            ScopedEvaluation evaluation(&captureCache);

            evaluation.materialize(captureGame, move.changes(), 1);

            require(captureCache.sameState(Incremental(captureGame)), "capture cache mismatch");
        }

        require(captureGame.sameState(before), "capture game restoration mismatch");

        require(captureCache.sameState(beforeCache), "capture cache restoration mismatch");
    }

    std::cout << "CAPTURE_RAII=PASS\n";

    require(game.sameState(originalGame), "final game mismatch");

    require(cache.sameState(originalCache), "final cache mismatch");

    std::cout << "SCOPED_EVALUATION_BYTES=" << sizeof(ScopedEvaluation) << '\n'
              << "SCOPED_EVALUATION_TEST=PASS\n";
}
