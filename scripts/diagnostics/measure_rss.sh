#!/usr/bin/env bash
set -Eeuo pipefail

cd "$(dirname "$0")/../.."

DEPTH="${1:-7}"
RUNS="${2:-3}"

if ! [[ "$DEPTH" =~ ^([1-9]|10)$ &&
        "$RUNS" =~ ^[1-9][0-9]*$ ]]; then
    echo "Usage : $0 [profondeur 1-10] [repetitions]"
    exit 2
fi

make -j"${JOBS:-2}"

if [[ ! -x /usr/bin/time ]]; then
    echo "GNU time est necessaire."
    exit 1
fi

# Mesurer le moteur dans sa configuration normale.
while IFS= read -r name; do
    unset "$name"
done < <(compgen -e | grep '^GOMOKU_' || true)

export LC_ALL=C

exec /usr/bin/time -v \
    ./Gomoku --bench --depth "$DEPTH" --runs "$RUNS"
