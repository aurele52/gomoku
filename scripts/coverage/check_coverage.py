#!/usr/bin/env python3
"""Verification du seuil de regression de la couverture locale."""

import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]

MAX_KNOWN_GAPS = 2

result = subprocess.run(
    [sys.executable,
     str(ROOT / "scripts/coverage/validate_candidate_coverage.py")],
    cwd=ROOT,
    text=True,
    stdout=subprocess.PIPE,
    stderr=subprocess.STDOUT,
)

print(result.stdout, end="")

if result.returncode:
    sys.exit(result.returncode)

match = re.search(
    r"TACTICAL_GAPS=\s*(\d+)",
    result.stdout
)

if not match:
    sys.exit("ERROR: resultat de couverture absent")

gaps = int(match.group(1))

if gaps > MAX_KNOWN_GAPS:
    sys.exit(
        f"REGRESSION: {gaps} lacunes, "
        f"maximum connu={MAX_KNOWN_GAPS}"
    )

print(
    f"COVERAGE_REGRESSION=PASS "
    f"gaps={gaps}/{MAX_KNOWN_GAPS}"
)
