#!/usr/bin/env python3
"""Validation des decisions tactiques du moteur officiel."""

import argparse
import re
import subprocess
from functools import partial
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
BINARY = ROOT / "Gomoku"


def run_case(name, player, stones, expected, captures=(0, 0), *, depth):
    failures = 0
    board = [["0"] * 19 for _ in range(19)]

    for owner, x, y in stones:
        board[y][x] = str(owner)

    state = (
        f"STATE {player} {len(stones)} 0 "
        f"{captures[0]} {captures[1]}\n"
        + "\n".join("".join(row) for row in board)
        + "\n"
    )

    print(f"\n===== {name} =====")
    print(f"Coups attendus : {sorted(expected)}")

    try:
        result = subprocess.run(
            [
                str(BINARY),
                "--engine",
                "--depth", str(depth),
            ],
            input=state,
            text=True,
            capture_output=True,
            timeout=30,
        )

        match = re.search(
            r"\bMOVE\s+(-?\d+)\s+(-?\d+)",
            result.stdout,
        )

        if result.returncode or not match:
            print(
                "Moteur",
                "ERREUR",
                result.stdout[-300:],
                result.stderr[-300:],
            )
            failures += 1
            return failures

        move = (
            int(match.group(1)),
            int(match.group(2)),
        )

        status = (
            "OK" if move in expected
            else "A ANALYSER"
        )

        if move not in expected:
            failures += 1

        print(
            f"Moteur : {move} — {status}"
        )

    except subprocess.TimeoutExpired:
        failures += 1
        print("Moteur", "TIMEOUT")
    return failures


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--depth", type=int, default=3)
    args = parser.parse_args()

    if not 1 <= args.depth <= 10:
        parser.error("Profondeur invalide")

    if not BINARY.is_file():
        parser.error(f"Moteur absent : {BINARY}")

    case = partial(run_case, depth=args.depth)
    failures = 0

    failures += case(
        "Victoire par cinq",
        1,
        [(1, x, 9) for x in range(7, 11)]
        + [
            (2, 3, 3),
            (2, 15, 15),
            (2, 3, 15),
            (2, 15, 3),
        ],
        {(6, 9), (11, 9)},
    )

    failures += case(
        "Bloquer quatre adverses",
        1,
        [(2, x, 9) for x in range(7, 11)]
        + [
            (1, 6, 9),
            (1, 3, 3),
            (1, 15, 15),
            (1, 3, 15),
        ],
        {(11, 9)},
    )

    failures += case(
        "Gagner par dix captures",
        1,
        [
            (1, 12, 9),
            (1, 4, 4),
            (1, 15, 15),
            (1, 3, 15),
            (2, 10, 9),
            (2, 11, 9),
            (2, 2, 2),
            (2, 16, 16),
        ],
        {(9, 9)},
        captures=(8, 0),
    )

    failures += case(
        "Casser cinq par une capture",
        2,
        [(1, x, 9) for x in range(7, 12)]
        + [(1, 9, 10)]
        + [
            (2, 9, 11),
            (2, 2, 2),
            (2, 16, 16),
            (2, 3, 15),
            (2, 15, 3),
            (2, 5, 5),
        ],
        {(9, 8)},
    )

    print(f"FAILURES={failures}")
    return 1 if failures else 0


if __name__ == "__main__":
    raise SystemExit(main())
