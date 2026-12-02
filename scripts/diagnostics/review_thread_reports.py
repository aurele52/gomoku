#!/usr/bin/env python3
"""Examine uniquement les signalements Valgrind deja identifies."""

from pathlib import Path
import re
import sys


def require(condition, message):
    if not condition:
        raise RuntimeError(message)


def read_report(directory, name):
    path = directory / (name + ".log")

    require(path.is_file(), f"Rapport absent : {name}")

    return path.read_text(errors="replace")


def check_functional(text, name, threads):
    require(
        f"TT_CONCURRENT=PASS threads={threads}" in text,
        f"Test TT incomplet : {name}",
    )

    require(
        f"LAZY_SEARCH=PASS threads={threads} " in text,
        f"Recherche incomplete : {name}",
    )

    require(
        "THREAD_AUDIT=PASS" in text,
        f"Audit fonctionnel absent : {name}",
    )


def error_summary(text, name):
    matches = re.findall(
        r"ERROR SUMMARY:\s*(\d+) errors from "
        r"(\d+) contexts",
        text,
    )

    require(
        len(matches) == 1,
        f"Resume absent ou ambigu : {name}",
    )

    errors, contexts = map(int, matches[0])

    require(
        errors >= contexts
        and ((errors == 0) == (contexts == 0)),
        f"Resume incoherent : {name}",
    )

    return errors, contexts


def atomic_location(block, address):
    pattern = (
        r"Location\s+"
        + re.escape(address)
        + r"\s+is 0 bytes inside "
        r"stopRequested\._M_base\._M_i,"
    )

    return bool(re.search(pattern, block, re.I))


def known_helgrind_context(block):
    header = re.search(
        r"Possible data race during (read|write) "
        r"of size 1 at (0x[0-9a-fA-F]+)",
        block,
    )

    if not header:
        return None

    operation, address = header.groups()

    conflict = re.search(
        r"This conflicts with a previous "
        r"(read|write) of size 1",
        block,
    )

    if not conflict:
        return None

    current = block[:conflict.start()]
    previous = block[conflict.start():]

    # Signal atomique d'annulation Lazy SMP.
    if atomic_location(block, address):
        current_atomic = (
            "load" if operation == "read" else "store"
        )

        previous_atomic = (
            "load" if conflict.group(1) == "read"
            else "store"
        )

        if (
            current_atomic != previous_atomic
            and re.search(
                rf"at 0x[0-9a-fA-F]+: {current_atomic} "
                r"\(atomic_base\.h:",
                current,
            )
            and re.search(
                rf"at 0x[0-9a-fA-F]+: {previous_atomic} "
                r"\(atomic_base\.h:",
                previous,
            )
            and "lazyCancellationRequested()" in block
            and "ParallelSearch::lazyTimed(" in block
            and "LazySMP.cpp:" in current
            and "LazySMP.cpp:" in previous
        ):
            return "ATOMIC_CANCELLATION"

    # Initialisation unique de la table d'unwinding
    # appartenant a libgcc, et non au moteur Gomoku.
    dwarf_location = re.search(
        r"Address\s+"
        + re.escape(address)
        + r'\s+is \d+ bytes inside data symbol '
          r'"dwarf_reg_size_table"',
        block,
        re.I,
    )

    if (
        operation == "read"
        and conflict.group(1) == "write"
        and dwarf_location
        and re.search(
            r"at 0x[0-9a-fA-F]+: "
            r"(?:_Unwind_SetSpColumn|_Unwind_GetGR|"
            r"_Unwind_SetGR|uw_install_context_1)"
            r"\s+\(unwind-dw2\.c:",
            current,
        )
        and re.search(
            r"at 0x[0-9a-fA-F]+: "
            r"init_dwarf_reg_size_table "
            r"\(unwind-dw2\.c:",
            previous,
        )
        and "pthread_once" in previous
        and "uw_init_context_1" in previous
        and "_Unwind_RaiseException" in previous
        and "__cxa_throw" in previous
    ):
        return "LIBGCC_UNWIND_INITIALIZATION"

    return None


def known_drd_context(block):
    header = re.search(
        r"Conflicting store by thread \d+ "
        r"at (0x[0-9a-fA-F]+) size 1",
        block,
    )

    if not header:
        return None

    address = header.group(1)

    if (
        atomic_location(block, address)
        and re.search(
            r"at 0x[0-9a-fA-F]+: store "
            r"\(atomic_base\.h:",
            block,
        )
        and "ParallelSearch::lazyTimed(" in block
        and "LazySMP.cpp:" in block
        and "declared at LazySMP.cpp:" in block
    ):
        return "ATOMIC_CANCELLATION"

    return None


def review(directory, failed_checks):
    reviewed_checks = 0

    # Les six executions TSan restent obligatoires.
    for lock in ("mutex", "atomic128"):
        for threads in (2, 4, 8):
            name = f"TSAN_{lock}_T{threads}"
            text = read_report(directory, name)

            check_functional(text, name, threads)

            require(
                not re.search(
                    r"WARNING: ThreadSanitizer|"
                    r"FATAL:|"
                    r"SUMMARY: ThreadSanitizer",
                    text,
                ),
                f"Erreur TSan : {name}",
            )

            print(f"REVIEW_{name}=PASS")

    # Verification memoire du chemin atomique.
    name = "MEMCHECK_ATOMIC128"
    text = read_report(directory, name)

    check_functional(text, name, 4)

    require(
        error_summary(text, name) == (0, 0),
        "Erreur Memcheck Atomic128",
    )

    print("REVIEW_MEMCHECK_ATOMIC128=PASS")

    # Examiner tous les rapports Helgrind et DRD.
    for tool in ("HELGRIND", "DRD"):
        for threads in (2, 4, 8):
            name = f"{tool}_MUTEX_T{threads}"

            text = read_report(directory, name)
            check_functional(text, name, threads)

            errors, contexts = error_summary(text, name)

            if contexts == 0:
                print(f"REVIEW_{name}=PASS")
                continue

            if tool == "HELGRIND":
                pattern = (
                    r"(?m)^==\d+== Possible data race"
                )
                classifier = known_helgrind_context
            else:
                pattern = (
                    r"(?m)^==\d+== Conflicting "
                )
                classifier = known_drd_context

            blocks = re.split(pattern, text)[1:]

            require(
                len(blocks) == contexts,
                f"Contextes non reconnus : {name} "
                f"trouves={len(blocks)} attendus={contexts}",
            )

            categories = {}

            for block in blocks:
                prefix = (
                    "Possible data race"
                    if tool == "HELGRIND"
                    else "Conflicting"
                )

                if tool == "DRD":
                    prefix += " "

                category = classifier(prefix + block)

                require(
                    category is not None,
                    f"Signalement inconnu : {name}\n"
                    + block[:2000],
                )

                categories[category] = (
                    categories.get(category, 0) + 1
                )

            reviewed_checks += 1

            print(
                f"REVIEW_{name}=KNOWN_REPORTS "
                f"errors={errors} contexts={contexts} "
                f"categories={categories}"
            )

    # Ne jamais accepter un autre echec du script.
    require(
        reviewed_checks == failed_checks,
        "Nombre d'echecs non explique : "
        f"examines={reviewed_checks} "
        f"total={failed_checks}",
    )

    print(f"KNOWN_FAILED_CHECKS={reviewed_checks}")
    print("UNKNOWN_FAILED_CHECKS=0")
    print("THREAD_REPORT_REVIEW=PASS")


if __name__ == "__main__":
    try:
        require(
            len(sys.argv) == 3,
            "Usage: review_thread_reports.py DIR FAILURES",
        )

        review(Path(sys.argv[1]), int(sys.argv[2]))

    except (RuntimeError, ValueError, OSError) as error:
        print(f"THREAD_REPORT_REVIEW=FAIL: {error}")
        raise SystemExit(1)
