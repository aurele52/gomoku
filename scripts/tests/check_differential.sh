#!/usr/bin/env bash
set -Eeuo pipefail

cd "$(dirname "$0")/../.."

ROOT="$PWD"
JOBS="${JOBS:-2}"
export LC_ALL=C

BASE="${HOME}/goinfre/gomoku-tools"

if [[ ! -d "${HOME}/goinfre" ]]; then
    BASE="${TMPDIR:-/tmp}"
fi

mkdir -p "$BASE"

TMP="$(mktemp -d "$BASE/differential.XXXXXXXX")"
trap 'rm -rf -- "$TMP"' EXIT

ORIGINAL_HASH="$(sha256sum "$ROOT/Gomoku")"

cp -a src tests web scripts docs "$TMP/"
cp -a Makefile README.md .clang-format .clang-tidy "$TMP/"

if [[ -f .gitignore ]]; then
    cp -a .gitignore "$TMP/"
fi

cd "$TMP"

echo "===== DIFFERENTIAL VERIFICATION BUILD ====="

make -j"$JOBS" \
    VERIFY_FLAGS=-DGOMOKU_TEST_VERIFY \
    check

make -j"$JOBS" \
    VERIFY_FLAGS=-DGOMOKU_TEST_VERIFY \
    check-extended

test "$ORIGINAL_HASH" = "$(sha256sum "$ROOT/Gomoku")"

echo "DIFFERENTIAL_PRODUCTION_UNCHANGED=PASS"
echo "DIFFERENTIAL_VALIDATION=PASS"
