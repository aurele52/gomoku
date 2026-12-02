#!/usr/bin/env python3
"""Validate the local Gomoku HTTP interface."""

import json
import os
import socket
import subprocess
import tempfile
import time

from pathlib import Path
from urllib.request import Request, urlopen
from urllib.error import HTTPError, URLError

ROOT = Path(__file__).resolve().parents[2]
os.chdir(ROOT)

env = {
    key: value
    for key, value in os.environ.items()
    if not key.startswith("GOMOKU_")
}

with socket.socket() as sock:
    sock.bind(("127.0.0.1", 0))
    port = sock.getsockname()[1]

base = f"http://127.0.0.1:{port}"
timings = []


def request(path, method="GET", expected=200):
    req = Request(base + path, method=method)
    started = time.monotonic()

    try:
        response = urlopen(req, timeout=5)
    except HTTPError as error:
        response = error

    with response:
        body = response.read()
        status = response.code

    elapsed = (time.monotonic() - started) * 1000

    assert status == expected, (
        path, status, expected, body
    )

    return body, elapsed


def api(path, method="POST", expected=200):
    body, elapsed = request(path, method, expected)
    return json.loads(body), elapsed


def position(state):
    return (
        state["board"],
        state["captures"],
        state["turns"],
        state["winner"],
        state["player"],
        state["history"],
    )


def check_search(state, elapsed, name):
    search = state["search"]

    assert search is not None
    assert 0 <= search["reachedDepth"] <= state["depth"]
    assert search["ms"] >= 0
    assert isinstance(search["maxPly"], int)
    assert search["maxPly"] >= 0

    timings.append(search["ms"])

    print(
        f"{name}: "
        f"depth={search['reachedDepth']} "
        f"maxPly={search['maxPly']} "
        f"search={search['ms']:.3f}ms "
        f"http={elapsed:.3f}ms"
    )


with tempfile.TemporaryFile() as log:
    engine = subprocess.Popen(
        [
            str(ROOT / "Gomoku"),
            "--web",
            "--port", str(port),
        ],
        env=env,
        stdout=log,
        stderr=subprocess.STDOUT,
    )

    try:
        # Wait until the local server is listening.
        for _ in range(100):
            if engine.poll() is not None:
                raise RuntimeError("Server stopped")

            try:
                state, _ = api("/api/state", "GET")
                break
            except (URLError, OSError):
                time.sleep(0.05)
        else:
            raise RuntimeError("Server unavailable")

        assert state["depth"] == 10
        assert state["turns"] == 0
        assert len(state["board"]) == 19
        assert all(len(row) == 19 for row in state["board"])

        html, _ = request("/")

        for marker in (
            b'id="ms"',
            b'id="hint"',
            b'id="showZones"',
            b'id="reachedDepth"',
            b'human-human',
            b'human-ai',
        ):
            assert marker in html

        print("WEB_PAGE=PASS")

        request("/architecture")

        print("ARCHITECTURE_PAGE=PASS")

        for asset in ['/js/inspection/controller.js', '/js/inspection/overlays.js', '/js/inspection/details.js', '/js/inspection/tooltip.js', '/js/inspection/descriptions.js', '/js/inspection/menu.js', '/js/inspection/last-move.js', '/js/inspection/search.js', '/js/app.js', '/css/main.css', '/css/architecture.css']:
            content, _ = request(asset)

            assert content == (
                ROOT / ("web" + asset)
            ).read_bytes(), asset

        print("WEB_STATIC_ASSETS=PASS")

        print("DEFAULT_DEPTH=PASS")

        # Human versus human.
        state, _ = api("/api/new?mode=human-human")

        assert state["mode"] == "human-human"
        assert state["depth"] == 10

        state, _ = api("/api/move?x=9&y=9")
        assert state["board"][9][9] == "1"
        assert state["player"] == 2

        state, _ = api("/api/move?x=8&y=9")
        assert state["board"][9][8] == "2"
        assert state["player"] == 1

        before = position(state)

        api("/api/move?x=9&y=9", expected=400)
        api("/api/move?x=-1&y=9", expected=400)
        api("/api/move?x=invalid&y=9", expected=400)
        api("/api/step", expected=400)

        state, _ = api("/api/state", "GET")

        assert position(state) == before

        print("HOTSEAT=PASS")
        print("INVALID_MOVES=PASS")

        # A hint must not modify the game.
        state, elapsed = api("/api/hint")

        assert position(state) == before
        assert state["hint"] is not None

        x, y = state["hint"]
        assert 0 <= x < 19 and 0 <= y < 19
        assert state["board"][y][x] == "0"

        check_search(state, elapsed, "HINT")
        print("HINT_NO_MUTATION=PASS")

        # Undo must restore captured stones.
        state, _ = api("/api/new?mode=human-human")

        for x, y in [(5, 4), (6, 4), (0, 0), (7, 4)]:
            state, _ = api(f"/api/move?x={x}&y={y}")

        before = position(state)

        state, _ = api("/api/move?x=8&y=4")

        assert state["captures"][1] == 2
        assert state["board"][4][6] == "0"
        assert state["board"][4][7] == "0"

        state, _ = api("/api/undo")

        assert position(state) == before

        print("UNDO_CAPTURE=PASS")

        # Human versus AI.
        state, _ = api("/api/new?mode=human-ai")
        state, _ = api("/api/move?x=9&y=9")

        api("/api/move?x=8&y=9", expected=400)

        state, elapsed = api("/api/step")

        assert state["turns"] == 2
        assert state["player"] == 1
        assert state["history"][-1]["player"] == 2

        check_search(state, elapsed, "HUMAN_AI")

        state, _ = api("/api/undo")

        assert state["turns"] == 0
        assert all(row == "0" * 19 for row in state["board"])
        assert state["captures"] == [0, 0, 0]
        assert state["search"] is None

        print("HUMAN_AI=PASS")
        print("UNDO=PASS")

        # Undo a human move before the AI responds.
        state, _ = api("/api/new?mode=human-ai")
        state, _ = api("/api/move?x=9&y=9")
        state, _ = api("/api/step")

        before = position(state)

        x, y = next(
            (x, y)
            for y, row in enumerate(state["board"])
            for x, cell in enumerate(row)
            if cell == "0"
        )

        state, _ = api(f"/api/move?x={x}&y={y}")
        assert state["player"] == 2

        state, _ = api("/api/undo")

        assert position(state) == before
        assert state["player"] == 1

        print("UNDO_PENDING_AI=PASS")

        # AI versus AI.
        state, _ = api("/api/new?mode=ai-ai")

        api("/api/move?x=9&y=9", expected=400)

        for i in range(24):
            if state["winner"] != 0:
                break

            state, elapsed = api("/api/step")
            assert state["turns"] == i + 1
            check_search(state, elapsed, f"AI_AI_{i+1}")

        print("AI_AI=PASS")

        # Incomplete requests must not block the server.
        with socket.create_connection(
            ("127.0.0.1", port), timeout=4
        ) as client:
            client.sendall(b"GET /api/state HTTP/1.1\r\n")
            assert client.recv(1) == b""

        api("/api/state", "GET")
        print("HTTP_TIMEOUT=PASS")

        # Oversized HTTP headers must be rejected.
        with socket.create_connection(
            ("127.0.0.1", port), timeout=4
        ) as client:
            header = b"GET /api/state HTTP/1.1\r\nX-Test: "
            client.sendall(
                header + b"a" * (16384 - len(header))
            )

            response = client.recv(4096)
            assert response.startswith(b"HTTP/1.1 400")

        api("/api/state", "GET")
        print("HTTP_HEADER_LIMIT=PASS")

        # A finished game must reject further moves.
        state, _ = api("/api/new?mode=human-human")

        moves = [
            (5, 9), (0, 0),
            (6, 9), (2, 0),
            (7, 9), (4, 0),
            (8, 9), (6, 0),
            (9, 9),
        ]

        for x, y in moves:
            state, _ = api(f"/api/move?x={x}&y={y}")

        assert state["winner"] == 1
        before = position(state)

        api("/api/move?x=18&y=18", expected=400)
        api("/api/hint", expected=400)
        api("/api/step", expected=400)

        state, _ = api("/api/state", "GET")
        assert position(state) == before

        print("TERMINAL_GAME_LOCK=PASS")

        # A new game must unlock the board.
        state, _ = api("/api/new?mode=human-human")
        assert state["winner"] == 0
        assert state["turns"] == 0

        print("NEW_GAME_UNLOCK=PASS")

        # Behavioral evaluation must use real moves only.
        state, _ = api("/api/new?mode=human-human")

        assert state["behavior"][1]["moves"] == 0
        assert state["behavior"][2]["moves"] == 0

        black = [
            (3, 9), (4, 9), (5, 9),
            (12, 13), (13, 13), (14, 13),
        ]

        white = [
            (0, 0), (2, 0), (4, 0),
            (6, 0), (8, 0), (10, 0),
        ]

        for i in range(6):
            if i == 5:
                previous = state["behavior"]

            x, y = black[i]
            state, _ = api(f"/api/move?x={x}&y={y}")

            x, y = white[i]
            state, _ = api(f"/api/move?x={x}&y={y}")

        assert state["behavior"][1]["moves"] == 6
        assert state["behavior"][1]["alignments"] == 2
        assert state["behavior"][1]["alignmentBoost"] == 10

        print("BEHAVIOR_REAL_MOVES=PASS")

        before = state["behavior"]

        state, _ = api("/api/hint")

        assert state["behavior"] == before
        assert state["hint"] is not None
        assert state["search"]["ms"] <= 500

        print("BEHAVIOR_HINT_NO_MUTATION=PASS")

        state, _ = api("/api/undo")
        state, _ = api("/api/undo")

        assert state["behavior"] == previous
        assert state["behavior"][1]["alignmentBoost"] == 0

        print("BEHAVIOR_UNDO=PASS")

        state, _ = api("/api/new?mode=human-human")

        for player in (1, 2):
            assert all(
                value == 0
                for value in state["behavior"][player].values()
            )

        print("BEHAVIOR_RESET=PASS")

        # Save/load/replay with captures and active behavior.
        state, _ = api("/api/new?mode=human-human&depth=8")

        moves = [
            (5, 4), (6, 4),
            (5, 12), (7, 4),
            (8, 4), (6, 12),
            (0, 0), (7, 12),
            (8, 12),
        ]

        snapshots = [state]

        for x, y in moves:
            state, _ = api(f"/api/move?x={x}&y={y}")
            snapshots.append(state)

        original = state

        assert original["captures"][1] == 4
        assert original["behavior"][1]["captureBoost"] == 10

        def load_route(moves, mode="human-human", depth=8):
            encoded = "".join(
                f"{x:02d}{y:02d}" for x, y in moves
            )

            return (
                f"/api/load?mode={mode}&depth={depth}"
                f"&count={len(moves)}&moves={encoded}"
            )

        # Every historical position must be identical.
        for turn, expected in enumerate(snapshots):
            replay, _ = api(f"/api/replay?turn={turn}")
            assert replay == expected

        state, _ = api("/api/state", "GET")
        assert state == original

        print("REPLAY_ALL_POSITIONS=PASS")
        print("REPLAY_NO_MUTATION=PASS")

        # Invalid replay requests must preserve the game.
        for turn in (-1, 10, 99999, "invalid"):
            api(f"/api/replay?turn={turn}", expected=400)

        state, _ = api("/api/state", "GET")
        assert state == original

        print("REPLAY_INVALID=PASS")

        # Reset and reconstruct the entire original game.
        api("/api/new?mode=human-ai")

        state, _ = api(load_route(moves))

        assert state == original

        print("LOAD_ROUNDTRIP=PASS")
        print("LOAD_CAPTURES=PASS")
        print("LOAD_BEHAVIOR=PASS")

        # Invalid imports must leave the entire game intact.
        invalid_imports = [
            load_route([(9, 9), (9, 9)]),
            load_route([(19, 9)]),
            load_route([], mode="invalid"),
            load_route([], depth=0),
            load_route([], depth=11),
            "/api/load?mode=human-human&depth=8&count=1&moves=123",
            "/api/load?mode=human-human&depth=8&count=1&moves=xx12",
            "/api/load?mode=human-human&depth=8&count=378&moves=",
            "/api/load?mode=human-human&depth=8&moves=",
        ]

        for route in invalid_imports:
            api(route, expected=400)

            state, _ = api("/api/state", "GET")
            assert state == original

        print("LOAD_INVALID_NO_MUTATION=PASS")

        # Restore an empty game.
        state, _ = api(load_route([]))
        assert state == snapshots[0]

        print("LOAD_EMPTY=PASS")

        # Import a completed game.
        terminal_moves = [
            (5, 9), (0, 0),
            (6, 9), (2, 0),
            (7, 9), (4, 0),
            (8, 9), (6, 0),
            (9, 9),
        ]

        state, _ = api(load_route(terminal_moves))

        assert state["winner"] == 1
        terminal = state

        api("/api/move?x=18&y=18", expected=400)

        api(
            load_route(terminal_moves + [(18, 18)]),
            expected=400
        )

        state, _ = api("/api/state", "GET")
        assert state == terminal

        replay, _ = api("/api/replay?turn=8")
        assert replay["winner"] == 0

        state, _ = api("/api/state", "GET")
        assert state == terminal

        print("LOAD_TERMINAL_LOCK=PASS")
        print("REPLAY_TERMINAL_NO_MUTATION=PASS")

        # Undo a loaded game.
        state, _ = api(load_route(moves))
        state, _ = api("/api/undo")

        assert state == snapshots[-2]

        print("LOAD_UNDO=PASS")
        print("SAVE_LOAD_REPLAY=PASS")

        # Inspection uses real engine data and never modifies the game.
        request("/js/inspection/controller.js")

        state, _ = api("/api/new?mode=human-human&depth=1")

        empty, _ = api("/api/inspect?turn=0")

        assert len(empty["cells"]) == 361
        assert all(c["legal"] for c in empty["cells"])

        center = empty["cells"][9 * 19 + 9]

        assert center["rank"] == 1
        assert sum(c["rank"] > 0 for c in empty["cells"]) == 1

        print("INSPECT_EMPTY_CANDIDATES=PASS")

        state, _ = api("/api/move?x=9&y=9")

        one, _ = api("/api/inspect?turn=1")

        assert one["hash"] == center["afterHash"]
        assert one["blackRows"][9] == 1 << 9
        assert all(r == 0 for r in one["whiteRows"])

        assert one["cells"][9 * 19 + 9]["stone"] == 1

        print("INSPECT_ZOBRIST_TRANSITION=PASS")
        print("INSPECT_BITBOARDS=PASS")

        # Verify capture preview against the actual game rules.
        state, _ = api("/api/new?mode=human-human&depth=1")

        for x, y in [(5, 4), (6, 4), (0, 0), (7, 4)]:
            state, _ = api(f"/api/move?x={x}&y={y}")

        original = state

        data, inspection_ms = api("/api/inspect?turn=4")

        print(
            f"INSPECT_HTTP_MS={inspection_ms:.3f}"
        )

        capture = data["cells"][4 * 19 + 8]

        assert capture["legal"]
        assert capture["capturedCount"] == 2

        assert sorted(capture["captured"]) == [
            [6, 4], [7, 4]
        ]

        current, _ = api("/api/state", "GET")
        assert current == original

        print("INSPECT_CAPTURE_PREVIEW=PASS")

        assert capture["incrementalHash"] == capture["afterHash"]
        assert capture["restoredHash"] == data["hash"]
        assert capture["restored"]
        assert capture["changedCells"] == 3
        assert data["lineCount"] == 112

        changed = capture["changedLines"]

        assert 4 < len(changed) <= 24
        assert len({line["id"] for line in changed}) == len(changed)

        # Independently reconstruct ternary codes.
        preview_board = [
            list(row) for row in original["board"]
        ]

        preview_board[4][8] = "1"

        for cx, cy in capture["captured"]:
            preview_board[cy][cx] = "0"

        for line in changed:
            before_code = 0
            after_code = 0

            for k in range(line["length"]):
                x = line["x"] + k * line["dx"]
                y = line["y"] + k * line["dy"]

                assert 0 <= x < 19
                assert 0 <= y < 19

                before_code = (
                    before_code * 3 +
                    int(original["board"][y][x])
                )

                after_code = (
                    after_code * 3 +
                    int(preview_board[y][x])
                )

            assert line["beforeCode"] == before_code
            assert line["afterCode"] == after_code

        print(
            "INSPECT_ACTUAL_CACHE_LINES=PASS "
            f"lines={len(changed)}"
        )

        assert len(data["features"]) == 3
        assert len(capture["features"]) == 3

        for side in (1, 2):
            assert capture["features"][side]["captureMoves"] >= 0

        print("INSPECT_FEATURES=PASS")
        print("INSPECT_APPLY_UNDO=PASS")
        print("INSPECT_NO_MUTATION=PASS")

        stone_hash = 0

        for cell in data["cells"]:
            stone_hash ^= int(cell["contribution"], 16)

            x, y = cell["x"], cell["y"]

            assert cell["stone"] == int(original["board"][y][x])

            assert bool(data["blackRows"][y] & (1 << x)) == (
                cell["stone"] == 1
            )

            assert bool(data["whiteRows"][y] & (1 << x)) == (
                cell["stone"] == 2
            )

        assert stone_hash == int(data["stonesHash"], 16)

        assert (
            stone_hash ^ int(data["metadataHash"], 16)
        ) == int(data["hash"], 16)

        print("INSPECT_ZOBRIST_XOR=PASS")

        ranks = sorted(c["rank"] for c in data["cells"] if c["rank"])
        assert ranks == list(range(1, len(ranks) + 1))

        print("INSPECT_CANDIDATE_RANKS=PASS")

        state, _ = api("/api/move?x=8&y=4")
        after, _ = api("/api/inspect?turn=5")

        assert after["hash"] == capture["afterHash"]

        assert after["staticScore"] == -capture["staticScore"]
        assert after["dynamicScore"] == -capture["dynamicScore"]

        print("INSPECT_CAPTURE_HASH=PASS")

        # Single-cell inspection for the last played move.
        single, _ = api(
            "/api/inspect?turn=4&cell=84"
        )

        assert single["position"] == data["position"]
        assert single["hash"] == data["hash"]

        assert len(single["cells"]) == 1
        assert single["cells"][0] == capture

        assert type(single["cells"][0]["changedCells"]) is int
        assert single["cells"][0]["changedCells"] == 3

        assert single["cells"][0]["afterHash"] == after["hash"]

        print("INSPECT_SINGLE_CELL=PASS")
        print("INSPECT_JSON_INTEGER=PASS")
        print("INSPECT_LAST_MOVE=PASS")

        api("/api/inspect?turn=4&cell=361", expected=400)
        api("/api/inspect?turn=4&cell=-2", expected=400)

        current, _ = api("/api/state", "GET")
        assert current == state

        print("INSPECT_SINGLE_CELL_NO_MUTATION=PASS")
        print("INSPECT_EVALUATION=PASS")

        # Inspect earlier positions without changing the live game.
        historical, _ = api("/api/inspect?turn=4")

        assert historical["hash"] == data["hash"]

        current, _ = api("/api/state", "GET")
        assert current == state

        print("INSPECT_REPLAY=PASS")

        api("/api/inspect?turn=-1", expected=400)
        api("/api/inspect?turn=999", expected=400)

        print("INSPECT_INVALID_REQUEST=PASS")

        # Search metrics are linked to the position being searched.
        state, _ = api("/api/hint")

        search = state["search"]
        work = search["work"]

        assert search["positionTurn"] == 5
        assert search["positionHash"] == after["hash"]
        assert search["positionPlayer"] == state["player"]

        assert work["ttHits"] <= work["ttProbes"]
        assert work["ttCutoffs"] <= work["ttHits"]

        print("INSPECT_SEARCH_STATS=PASS")

        # Completed games expose no legal moves.
        state, _ = api(load_route(terminal_moves))

        terminal_data, _ = api(
            f"/api/inspect?turn={state['turns']}"
        )

        assert not any(c["legal"] for c in terminal_data["cells"])
        assert not any(c["rank"] for c in terminal_data["cells"])

        print("INSPECT_TERMINAL=PASS")
        print("INSPECTOR_API=PASS")

        # Advanced search traces must be explicitly requested.
        request("/js/inspection/search.js")

        state, _ = api(
            load_route(
                [(9, 9), (0, 0), (10, 9), (2, 0)],
                depth=4
            )
        )

        before = position(state)

        state, _ = api("/api/hint")

        assert "trace" not in state["search"]

        print("TRACE_DISABLED_DEFAULT=PASS")

        state, _ = api("/api/hint?trace=1")

        assert position(state) == before

        search = state["search"]
        trace = search["trace"]

        assert trace["iterations"]
        assert trace["root"]

        assert trace["iterations"][-1]["depth"] == \
            search["reachedDepth"]

        assert trace["iterations"][-1]["move"] == \
            state["hint"]

        assert trace["iterations"][-1]["score"] == \
            search["score"]

        depths = [i["depth"] for i in trace["iterations"]]

        assert depths == sorted(set(depths))

        print("TRACE_COMPLETED_ITERATIONS=PASS")
        print("TRACE_NO_MUTATION=PASS")

        ranks = [r["rank"] for r in trace["root"]]

        assert ranks == list(range(1, len(ranks) + 1))

        assert all(
            0 <= r["x"] < 19 and 0 <= r["y"] < 19
            for r in trace["root"]
        )

        evaluated = [
            r for r in trace["root"] if r["evaluated"]
        ]

        assert evaluated

        assert all(
            r["attempted"] and r["legal"] and r["eligible"]
            for r in evaluated
        )

        print("TRACE_ROOT_ORDER=PASS")

        for r in evaluated:
            assert r["alpha"] < r["beta"]

            if r["researched"]:
                assert r["scout"]

        print("TRACE_PVS_WINDOWS=PASS")

        counters = [
            "nodes",
            "evaluations",
            "cutoffs",
            "ttProbes",
            "ttHits",
            "ttCutoffs",
            "lmrReductions",
            "lmrResearches",
            "pvsScouts",
            "pvsResearches",
        ]

        for r in evaluated:
            b = r["branch"]

            assert all(b[k] >= 0 for k in counters)

            assert b["ttHits"] <= b["ttProbes"]
            assert b["ttCutoffs"] <= b["ttHits"]
            assert b["lmrResearches"] <= b["lmrReductions"]
            assert b["pvsResearches"] <= b["pvsScouts"]

        iteration = trace["iterations"][-1]

        assert sum(
            r["branch"]["nodes"] for r in evaluated
        ) == iteration["nodes"]

        for key in counters:
            assert sum(
                r["branch"][key] for r in evaluated
            ) <= search["work"][key]

        print("TRACE_BRANCH_STATISTICS=PASS")

        assert search["ms"] <= 500

        print(f"TRACE_TIME_LIMIT=PASS ms={search['ms']:.3f}")

        # Compare actual child hashes against independent previews.
        data, _ = api(
            f"/api/inspect?turn={search['positionTurn']}"
        )

        assert data["hash"] == search["positionHash"]

        for r in evaluated:
            preview = data["cells"][r["y"] * 19 + r["x"]]

            assert preview["legal"]
            assert preview["afterHash"] == r["childHash"]

        print("TRACE_ROOT_HASHES=PASS")

        assert trace["ttAvailable"]

        entries = [r for r in evaluated if r["tt"]]

        for r in entries:
            entry = r["tt"]

            assert entry["key"] == r["childHash"]
            assert entry["depth"] >= 0

            assert entry["bound"] in (
                "EXACT", "LOWER", "UPPER"
            )

        print(f"TRACE_TT_KEYS=PASS entries={len(entries)}")

        # Worker selection and aggregate work.
        if trace["workers"]:
            worker = trace["workers"][trace["selectedWorker"]]

            assert worker["depth"] == search["reachedDepth"]
            assert worker["move"] == state["hint"]
            assert worker["score"] == search["score"]

            assert sum(
                w["nodes"] for w in trace["workers"]
            ) == search["work"]["nodes"]

        print(
            "TRACE_WORKERS=PASS "
            f"count={len(trace['workers'])}"
        )

        assert len(trace["history"][1]) == 361
        assert len(trace["history"][2]) == 361
        assert len(trace["killers"]) == 64

        print("TRACE_ORDERING_MEMORY=PASS")

        # Replay every move of the TT line using actual rules.
        original = state

        if trace["ttLine"]:
            assert trace["ttLine"][0] == state["hint"]

            assert len(trace["ttLine"]) <= search["reachedDepth"]

            original_moves = [
                (m["x"], m["y"]) for m in state["history"]
            ]

            line = [
                tuple(m) for m in trace["ttLine"]
            ]

            loaded, _ = api(
                load_route(original_moves + line, depth=4)
            )

            assert loaded["turns"] == \
                original["turns"] + len(line)

            api(load_route(original_moves, depth=4))

        print(f"TRACE_TT_LINE=PASS length={len(trace['ttLine'])}")

        # Trace remains attached to the position before an AI move.
        state, _ = api(
            load_route([(9, 9)], mode="ai-ai", depth=3)
        )

        state, _ = api("/api/step?trace=1")

        assert state["turns"] == 2

        search = state["search"]

        assert search["positionTurn"] == 1
        assert search["positionPlayer"] == 2

        previous, _ = api("/api/inspect?turn=1")

        assert previous["hash"] == search["positionHash"]

        current, _ = api("/api/state", "GET")
        assert current == state

        print("TRACE_PRE_MOVE_POSITION=PASS")

        # Subsequent untraced searches must not reuse old traces.
        state, _ = api("/api/step")

        assert "trace" not in state["search"]

        print("TRACE_NO_STALE_DATA=PASS")

        # Completed games cannot start a traced search.
        api(load_route(terminal_moves))

        api("/api/hint?trace=1", expected=400)

        print("TRACE_TERMINAL_LOCK=PASS")
        print("SEARCH_INSPECTION_API=PASS")

        # Removed laboratory and unknown routes.
        request("/lab", expected=404)
        request("/api/lab/resources.csv", expected=404)
        request("/api/lab/performance.csv", expected=404)
        request("/api/lab/profile.csv", expected=404)
        request("/api/lab/league.csv", expected=404)
        request("/unknown", expected=404)

        print("LAB_REMOVED=PASS")
        print("UNKNOWN_ROUTE=PASS")

        mean = sum(timings) / len(timings)
        maximum = max(timings)

        print(f"SEARCHES={len(timings)}")
        print(f"MEAN_MS={mean:.3f}")
        print(f"MAX_MS={maximum:.3f}")

        assert mean <= 500, "Average time exceeds 500ms"
        assert maximum <= 500, "A search exceeds 500ms"

        print("TIME_LIMIT=PASS")
        print("WEB_API_AUDIT=PASS")

    except Exception:
        log.seek(0)
        print(log.read().decode(errors="replace"))
        raise

    finally:
        if engine.poll() is None:
            engine.terminate()

            try:
                engine.wait(timeout=3)
            except subprocess.TimeoutExpired:
                engine.kill()
                engine.wait()
