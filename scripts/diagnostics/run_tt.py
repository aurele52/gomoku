#!/usr/bin/env python3
"""Execute une commande avec un verrou TT de test explicite."""

import os
import sys

if len(sys.argv) < 3:
    raise SystemExit("Usage: run_tt.py MODE COMMAND [ARGS...]")

mode = sys.argv[1]
command = sys.argv[2:]

if mode not in ("mutex", "atomic128"):
    raise SystemExit("Invalid test TT lock mode")

os.execvp(
    command[0],
    command + ["--tt-lock=" + mode],
)
