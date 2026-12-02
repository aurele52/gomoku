#!/usr/bin/env bash
set -Eeuo pipefail

cd "$(dirname "$0")/.."
export LC_ALL=C

MODE="${1:-quick}"
JOBS="${JOBS:-2}"

# Utiliser la configuration officielle du moteur.
while IFS= read -r name; do
    unset "$name"
done < <(compgen -e | grep '^GOMOKU_' || true)

case "$MODE" in
    smoke)
        make -j"$JOBS"
        make check-smoke
        ;;

    quick)
        make -j"$JOBS"
        make check
        ;;

    parallel)
        make -j"$JOBS"
        make check-parallel
        ;;

    full)
        make -j"$JOBS"
        make check-all
        make check-web
        ;;

    sanitizers)
        TMP="$(mktemp -d)"
        trap 'rm -rf -- "$TMP"' EXIT

        CXX="${SANITIZER_CXX:-clang++}"

        FLAGS=(
            -std=c++17
            -O1 -g
            -pthread
            -Wall -Wextra -Werror
            -fno-omit-frame-pointer
            -fsanitize=address,undefined
            -DGOMOKU_ENABLE_PARALLEL
            -Isrc -Itests -Itests/reference
        )

        SOURCES=(
            src/parallel/Parallel.cpp
            src/parallel/Affinity.cpp
            src/parallel/LazySMP.cpp
            src/memory/SharedTT.cpp
            src/search/Search.cpp
            src/search/Candidates.cpp
            src/search/IterativeDeepening.cpp
            src/search/Negamax.cpp
            src/search/RootSearch.cpp
            src/game/Game.cpp src/game/FreeThree.cpp src/game/Transitions.cpp
            src/evaluation/Evaluation.cpp src/evaluation/Patterns.cpp src/evaluation/LineLayout.cpp src/evaluation/Incremental.cpp
        )

        sanitize_profile() {
            local profile="$1"
            local architecture="$2"
            shift 2

            local directory="$TMP/$profile"
            local source object test
            local -a objects=()

            mkdir -p "$directory"

            echo "===== SANITIZER PROFILE: $profile ====="

            for source in "${SOURCES[@]}"; do
                object="$directory/${source//\//_}.o"

                "$CXX" "${FLAGS[@]}" "$architecture" \
                    -c "$source" -o "$object"

                objects+=("$object")
            done

            for test in "$@"; do
                local -a test_sources=()

                mapfile -t test_sources < <(
                    find tests -type f -name "$test.cpp"
                )

                if [[ "${#test_sources[@]}" -ne 1 ]]; then
                    echo "Source de test introuvable ou ambigue : $test"
                    return 1
                fi

                echo "===== SANITIZERS: $test ====="

                "$CXX" "${FLAGS[@]}" "$architecture" \
                    "${test_sources[0]}" \
                    "${objects[@]}" \
                    -o "$directory/$test"

                ASAN_OPTIONS=halt_on_error=1 \
                UBSAN_OPTIONS=halt_on_error=1 \
                    timeout 240 "$directory/$test"
            done
        }

        # Tester le verrouillage portable de la TT partagee.
        sanitize_profile portable -mno-cx16 \
            test_apply_undo \
            test_scoped_evaluation \
            test_search \
            test_tt_regression \
            test_shared_tt \
            test_shared_tt_locks

        # Tester la TT optimisee avec Atomic128.
        sanitize_profile atomic128 -mcx16 \
            test_shared_tt_atomic \
            test_search_integration
        ;;

    *)
        echo "Usage: $0 {smoke|quick|parallel|sanitizers|full}"
        exit 2
        ;;
esac

echo "VALIDATION_${MODE}=PASS"
