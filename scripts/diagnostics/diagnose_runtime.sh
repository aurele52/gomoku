#!/usr/bin/env bash
set -Eeuo pipefail

cd "$(dirname "$0")/../.."

export LC_ALL=C

MODE="${1:-all}"
LIMIT="${DIAGNOSTIC_TIMEOUT:-600}"
OUT="$(mktemp -d /tmp/gomoku-runtime.XXXXXXXX)"
CXX="${DIAGNOSTIC_CXX:-clang++}"

CHECK_ERRORS=0
PROFILE_ERRORS=0

case "$MODE" in
    all|memory|threads|performance) ;;
    *)
        echo "Usage : $0 {all|memory|threads|performance}"
        exit 2
        ;;
esac

# Retrouver la configuration normale du moteur.
while IFS= read -r name; do
    unset "$name"
done < <(compgen -e | grep '^GOMOKU_' || true)

echo "REPORT_DIR=$OUT"

make -j"${JOBS:-2}" > "$OUT/build.log" 2>&1 || {
    tail -n 40 "$OUT/build.log"
    exit 1
}

PRODUCTION_HASH="$(sha256sum Gomoku)"

mapfile -t SOURCES < <(
    find src -type f -name '*.cpp' | sort
)

mapfile -t CORE < <(
    find src/game src/evaluation src/search \
        src/memory src/parallel src/tactics \
        -type f -name '*.cpp' | sort
)

FLAGS=(
    -std=c++17
    -O1
    -g
    -gdwarf-4
    -fno-omit-frame-pointer
    -march=x86-64
    -mcx16
    -pthread
    -Wall
    -Wextra
    -Werror
    -DGOMOKU_ENABLE_PARALLEL
    -Isrc -Itests
)

run_check() {
    local name="$1"
    shift

    local status=0

    timeout --kill-after=10s "$LIMIT" \
        "$@" > "$OUT/$name.log" 2>&1 || status=$?

    case "$status" in
        0)
            echo "$name=PASS"
            ;;
        124|137)
            echo "$name=INCOMPLETE timeout=$status"
            CHECK_ERRORS=$((CHECK_ERRORS + 1))
            ;;
        *)
            echo "$name=FAIL exit=$status"
            CHECK_ERRORS=$((CHECK_ERRORS + 1))
            ;;
    esac

    grep -E \
        'ERROR SUMMARY:|definitely lost:|indirectly lost:|possibly lost:|still reachable:|THREAD_AUDIT=|WARNING: ThreadSanitizer|FATAL: ThreadSanitizer' \
        "$OUT/$name.log" | tail -n 12 || true
}

run_profile() {
    local name="$1"
    shift

    local status=0

    timeout --kill-after=10s "$LIMIT" \
        "$@" > "$OUT/$name.log" 2>&1 || status=$?

    if [[ "$status" -eq 0 ]]; then
        echo "$name=PASS"
    else
        echo "$name=INCOMPLETE exit=$status"
        tail -n 5 "$OUT/$name.log"
        PROFILE_ERRORS=$((PROFILE_ERRORS + 1))
    fi
}

# ==================================================
# Compilation temporaire pour les diagnostics
# ==================================================

build_diagnostic() {
    local name="$1"
    shift

    echo "BUILD_$name"

    "$CXX" "${FLAGS[@]}" "$@" \
        -o "$OUT/$name" \
        > "$OUT/build-$name.log" 2>&1 || {
            tail -n 50 "$OUT/build-$name.log"
            exit 1
        }
}

# ==================================================
# Memcheck
# ==================================================

if [[ "$MODE" == all || "$MODE" == memory ]]; then
    echo "===== MEMCHECK ====="

    build_diagnostic Gomoku-diagnostic "${SOURCES[@]}"
    build_diagnostic Gomoku-smoke tests/game/test_smoke.cpp src/game/Game.cpp src/game/FreeThree.cpp src/game/Transitions.cpp || exit $?

    MEMCHECK=(
        valgrind
        --tool=memcheck
        --leak-check=full
        --show-leak-kinds=all
        --errors-for-leak-kinds=definite,indirect,possible
        --track-origins=yes
        --track-fds=yes
        --read-var-info=yes
        --num-callers=40
        --error-exitcode=97
    )

    run_check MEMCHECK_SELF_TEST \
        "${MEMCHECK[@]}" \
        "$OUT/Gomoku-smoke"

    run_check MEMCHECK_SEARCH \
        "${MEMCHECK[@]}" \
        "$OUT/Gomoku-diagnostic" \
        --bench --depth 6 --runs 3

    # Tester egalement le vrai executable optimise.
    run_check MEMCHECK_PRODUCTION \
        "${MEMCHECK[@]}" \
        ./Gomoku --bench --depth 5 --runs 1
fi

# ==================================================
# Test concurrent cible
# ==================================================

if [[ "$MODE" == all || "$MODE" == threads ]]; then
    echo "===== THREADS ====="

    cat > "$OUT/thread_audit.cpp" <<'CPP'
#include "game/Game.hpp"
#include "memory/SharedTT.hpp"
#include "parallel/Parallel.hpp"
#include "search/Search.hpp"

#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <thread>
#include <vector>

static void require(bool condition, const char* message) {
    if (!condition)
        throw std::runtime_error(message);
}

static void testTable(unsigned threads) {
    SharedTranspositionTable table(2);

    std::vector<std::thread> workers;
    std::vector<unsigned> errors(threads, 0);
    std::vector<unsigned> hits(threads, 0);

    for (unsigned id = 0; id < threads; ++id) {
        workers.emplace_back([&, id] {
            for (unsigned i = 0; i < 10000; ++i) {
                // Une cle commune et une cle propre au worker.
                const std::uint64_t key =
                    i % 2 == 0 ? 42 : 1000 + id;

                const int x = static_cast<int>((i + id) % 10);
                const int score = 1000 + x;

                table.store(
                    key,
                    5,
                    score,
                    SharedTranspositionTable::Bound::Exact,
                    {x, 9}
                );

                const auto entry = table.probe(key);

                if (!entry)
                    continue;

                ++hits[id];

                const Move move = entry->bestMove;

                // Verifier la coherence du payload complet.
                if (entry->key != key ||
                    entry->depth != 5 ||
                    entry->score != 1000 + move.x ||
                    move.x < 0 ||
                    move.x > 9 ||
                    move.y != 9) {
                    ++errors[id];
                }
            }
        });
    }

    for (auto& worker : workers)
        worker.join();

    for (unsigned id = 0; id < threads; ++id) {
        require(errors[id] == 0, "Incoherence de la TT");
        require(hits[id] > 0, "Aucune lecture TT validee");
    }

    std::cout << "TT_CONCURRENT=PASS threads="
              << threads << '\n';
}

static void testLazy(unsigned threads) {
    Game game;

    const Move opening[] = {
        {9, 9}, {10, 9},
        {8, 8}, {11, 10},
        {10, 10}, {8, 9},
        {7, 9}, {11, 11}
    };

    for (unsigned i = 0; i < 8; ++i) {
        require(
            game.play(opening[i], 1 + i % 2),
            "Position de test illegale"
        );
    }

    require(game.winner == 0, "Position terminale");

    const Game original = game;

    Search search(4);

    // Budget volontairement plus large sous instrumentation.
    const auto result = ParallelSearch::lazyTimed(
        search, game, 1, threads, 10000
    );

    require(
        result.workers.size() == threads,
        "Nombre de workers incorrect"
    );

    require(
        game.sameState(original),
        "Mutation de la position racine"
    );

    require(
        result.selected.reachedDepth > 0,
        "Aucune iteration terminee"
    );

    Game next = game;

    require(
        next.play(result.selected.move, 1),
        "Coup retourne illegal"
    );

    std::cout << "LAZY_SEARCH=PASS threads="
              << threads
              << " depth=" << result.selected.reachedDepth
              << '\n';
}

#include "common/TTLockTest.hpp"

int main(int argc, char** argv) {
    GomokuTests::configureTTLockTest(argc, argv);
    try {
        const unsigned threads =
            argc > 1 ? std::stoul(argv[1]) : 4;

        require(
            threads >= 2 && threads <= 12,
            "Nombre de threads invalide"
        );

        testTable(threads);
        testLazy(threads);

        std::cout << "THREAD_AUDIT=PASS\n";

        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
CPP

    build_diagnostic thread-audit \
        "$OUT/thread_audit.cpp" "${CORE[@]}"

    for threads in 2 4 8; do
        run_check "HELGRIND_MUTEX_T$threads" \
            python3 scripts/diagnostics/run_tt.py mutex \
            valgrind \
            --tool=helgrind \
            --history-level=full \
            --track-lockorders=yes \
            --read-var-info=yes \
            --fair-sched=yes \
            --num-callers=40 \
            --error-exitcode=97 \
            "$OUT/thread-audit" "$threads"

        run_check "DRD_MUTEX_T$threads" \
            python3 scripts/diagnostics/run_tt.py mutex \
            valgrind \
            --tool=drd \
            --check-stack-var=yes \
            --read-var-info=yes \
            --show-confl-seg=yes \
            --fair-sched=yes \
            --num-callers=40 \
            --error-exitcode=97 \
            "$OUT/thread-audit" "$threads"
    done

    # Verification memoire du chemin Atomic128.
    run_check MEMCHECK_ATOMIC128 \
        python3 scripts/diagnostics/run_tt.py atomic128 \
        valgrind \
        --tool=memcheck \
        --leak-check=full \
        --show-leak-kinds=all \
        --errors-for-leak-kinds=definite,indirect,possible \
        --track-origins=yes \
        --num-callers=40 \
        --error-exitcode=97 \
        "$OUT/thread-audit" 4

    # TSan est compile separement de ASan et Valgrind.
    build_diagnostic thread-audit-tsan \
        -fsanitize=thread \
        "$OUT/thread_audit.cpp" "${CORE[@]}"

    for lock in mutex atomic128; do
        for threads in 2 4 8; do
            run_check "TSAN_${lock}_T$threads" \
                env \
                TSAN_OPTIONS=halt_on_error=1:exitcode=97 \
                python3 scripts/diagnostics/run_tt.py "$lock" \
                "$OUT/thread-audit-tsan" "$threads"
        done
    done
fi

# ==================================================
# Profilage des performances
# ==================================================

if [[ "$MODE" == all || "$MODE" == performance ]]; then
    echo "===== PERFORMANCE ====="

    run_profile CALLGRIND \
        valgrind \
        --tool=callgrind \
        --cache-sim=yes \
        --branch-sim=yes \
        --collect-jumps=yes \
        --callgrind-out-file="$OUT/callgrind.out" \
        ./Gomoku --bench --depth 6 --runs 3

    if [[ -s "$OUT/callgrind.out" ]]; then
        callgrind_annotate \
            --inclusive=no \
            --auto=no \
            "$OUT/callgrind.out" \
            > "$OUT/callgrind-report.txt" 2>&1 || true
    fi

    run_profile CACHEGRIND \
        valgrind \
        --tool=cachegrind \
        --cache-sim=yes \
        --branch-sim=yes \
        --cachegrind-out-file="$OUT/cachegrind.out" \
        ./Gomoku --bench --depth 6 --runs 3

    if [[ -s "$OUT/cachegrind.out" ]]; then
        cg_annotate \
            --auto=no \
            "$OUT/cachegrind.out" \
            > "$OUT/cachegrind-report.txt" 2>&1 || true
    fi

    run_profile MASSIF \
        valgrind \
        --tool=massif \
        --stacks=yes \
        --time-unit=B \
        --massif-out-file="$OUT/massif.out" \
        ./Gomoku --bench --depth 6 --runs 3

    if [[ -s "$OUT/massif.out" ]]; then
        ms_print "$OUT/massif.out" \
            > "$OUT/massif-report.txt" 2>&1 || true
    fi

    run_profile PERF_STAT \
        perf stat -r 3 \
        -e task-clock,context-switches,cpu-migrations,page-faults \
        -e cycles:u,instructions:u,branches:u,branch-misses:u \
        -e cache-references:u,cache-misses:u \
        -- ./Gomoku --bench --depth 7 --runs 30

    run_profile PERF_RECORD \
        perf record \
        -e cycles:u \
        -F 499 \
        --call-graph dwarf,16384 \
        -o "$OUT/perf.data" \
        -- ./Gomoku --bench --depth 7 --runs 60

    if [[ -s "$OUT/perf.data" ]]; then
        perf report \
            --stdio \
            --no-children \
            --percent-limit 1 \
            -i "$OUT/perf.data" \
            > "$OUT/perf-report.txt" 2>&1 || true
    fi
fi

# ==================================================
# Verification du binaire officiel
# ==================================================

test "$PRODUCTION_HASH" = "$(sha256sum Gomoku)"

echo "PRODUCTION_UNCHANGED=PASS"
echo "CHECK_ERRORS=$CHECK_ERRORS"
echo "PROFILE_INCOMPLETE=$PROFILE_ERRORS"
echo "REPORT_DIR=$OUT"

if [[ "$CHECK_ERRORS" -eq 0 ]]; then
    echo "RUNTIME_CHECKS=PASS"
else
    # Examiner les signalements connus sans masquer les autres.
    if [[ "$MODE" == threads && "${PROFILE_ERRORS}" == 0 ]] &&
        python3 scripts/diagnostics/review_thread_reports.py \
            "$OUT" "$CHECK_ERRORS"; then
        echo "RUNTIME_CHECKS=KNOWN_REPORTS_REVIEWED"
        exit 0
    fi
    echo "RUNTIME_CHECKS=REVIEW_REQUIRED"
    exit 1
fi
