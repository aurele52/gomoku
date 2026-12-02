#!/usr/bin/env python3
"""Couverture tactique en milieu et fin de partie."""

from pathlib import Path as _GomokuPath
_GOMOKU_PROJECT_ROOT = _GomokuPath(__file__).resolve().parents[2]


from collections import Counter
from pathlib import Path
import csv
import importlib.util
import re
import subprocess

ROOT = Path(str(_GOMOKU_PROJECT_ROOT))
OUT = Path("/tmp/gomoku-candidate-audit")
OUT.mkdir(parents=True, exist_ok=True)

source = ROOT / "tests/search/test_candidate_coverage.cpp"
moves_file = (
    ROOT / "tests/fixtures/late_game_moves.csv"
)

for path in (source, moves_file):
    if not path.is_file():
        raise SystemExit(f"MISSING={path}")

spec = importlib.util.spec_from_file_location(
    "gomoku_coverage_fixtures", ROOT / "scripts/coverage/coverage_fixtures.py"
)
arena = importlib.util.module_from_spec(spec)
spec.loader.exec_module(arena)

with moves_file.open(newline="") as f:
    records = list(csv.DictReader(f))

samples = []
lengths = []
colors = Counter()

for game_id in range(1, 25):
    opening = list(
        arena.OPENINGS[
            ((game_id - 1) // 2) % len(arena.OPENINGS)
        ][1]
    )

    rows = sorted(
        (
            r for r in records
            if int(r["game"]) == game_id
        ),
        key=lambda r: int(r["turn"])
    )

    expected = list(range(
        len(opening) + 1,
        len(opening) + len(rows) + 1
    ))

    if [int(r["turn"]) for r in rows] != expected:
        raise SystemExit(f"INVALID_HISTORY={game_id}")

    history = opening + [
        (int(r["x"]), int(r["y"]))
        for r in rows
    ]

    total = len(history)

    # Nombre impair de coups => blancs a jouer.
    middle = total // 2
    if middle % 2 == 0:
        middle += 1

    # Nombre pair de coups => noirs a jouer.
    late = total - 3
    if late % 2:
        late -= 1

    if not (len(opening) < middle < late < total):
        raise SystemExit(f"INVALID_LENGTHS={game_id}")

    for label, n in (
        ("middle", middle),
        ("late", late),
    ):
        name = f"g{game_id:02d}_{label}_t{n}"
        samples.append((name, history[:n]))
        lengths.append(n)
        colors[1 + n % 2] += 1

if len(samples) != 48 or colors[1] != 24 or colors[2] != 24:
    raise SystemExit("UNBALANCED_SAMPLE")

data = [str(len(samples))]

for name, history in samples:
    data.append(f"{name} {len(history)}")
    data.extend(f"{x} {y}" for x, y in history)

input_file = OUT / "late_openings.in"
input_file.write_text("\n".join(data) + "\n")

binary = OUT / "coverage_late"

print("===== COMPILATION =====", flush=True)

subprocess.run(
    [
        "g++", "-std=c++17", "-O2",
        "-Wall", "-Wextra", "-pedantic",
        "-Isrc",
        str(source),
        "src/game/Game.cpp",
        "src/game/FreeThree.cpp",
        "src/game/Transitions.cpp",
        "-o", str(binary),
    ],
    cwd=ROOT,
    check=True,
)

print("BUILD=PASS")
print("\n===== NOUVEL ECHANTILLON =====")
print("POSITIONS=", len(samples))
print("PLAYER_1=", colors[1])
print("PLAYER_2=", colors[2])
print("MIN_TURNS=", min(lengths))
print("MAX_TURNS=", max(lengths))

print("\n===== AUDIT =====", flush=True)

result = subprocess.run(
    [str(binary)],
    input=input_file.read_text(),
    text=True,
    capture_output=True,
    timeout=30,
)

log_file = OUT / "late_coverage.log"
log_file.write_text(result.stdout + result.stderr)

if result.returncode:
    print(result.stderr[-3000:])
    raise SystemExit(f"AUDIT_FAILED={result.returncode}")

match = re.search(
    r"===== 48 POSITIONS DU CORPUS ====="
    r"(.*?)"
    r"===== 4 SCENARIOS SYNTHETIQUES =====",
    result.stdout,
    re.S,
)

if not match:
    raise SystemExit("SUMMARY_MISSING")

summary = dict(
    (key, int(value))
    for key, value in re.findall(
        r"^([A-Z_]+)=(\d+)$",
        match.group(1),
        re.M,
    )
)

for key in (
    "LEGAL",
    "LOCAL",
    "DISTANT",
    "IMMEDIATE_WINS",
    "MISSED_WINS",
    "CAPTURES",
    "MISSED_CAPTURES",
    "DEFENSES",
    "MISSED_DEFENSES",
):
    print(f"{key}={summary[key]}")

print("\n===== POSITIONS TACTIQUES =====")

interesting = [
    line for line in result.stdout.splitlines()
    if line.startswith("CASE=") and (
        re.search(r"\bWIN=[1-9]", line)
        or re.search(r"\bOPP_THREAT=[1-9]", line)
        or re.search(r"\bMISSED=[1-9]", line)
    )
]

for line in interesting[:20]:
    print(line)

print("TACTICAL_CASES=", len(interesting))

missing = sum(
    summary[key] for key in (
        "MISSED_WINS",
        "MISSED_CAPTURES",
        "MISSED_DEFENSES",
    )
)

print("\n===== CONCLUSION =====")
print("TACTICAL_GAPS=", missing)
print("SOURCE_CHANGES=0")
print("REPORT=", log_file)
print(
    "STATUS=",
    "PASS" if missing == 0 else "GAPS_FOUND"
)
