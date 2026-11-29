#!/usr/bin/env python3
"""The one-off conversion of the expected screens for M7 (REAL_DESIGN.md 6.1,
9.1). Each step rewrites the screens of the cases in place; run each once, in
the plan's order.

  relayout.py STEP [CASE...]     all of tests/cases/ when no case is named

  sound     the sound block as M7's (42 rows, verdict last)
  rows      42 rows to 34
  columns   the verdict first, evidence at column 4
  came      ~ for a test that came and went
  title     SE/30 DIAG 0.7 and the interrupt button's hint
"""

import glob
import os
import sys

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
CASES = os.path.join(ROOT, "tests", "cases")
VERDICTS = "✓×–"


def inner(row):
    return row[2:-2]


def frame(row, text):
    return row[:2] + text + row[-2:]


def is_test(text):
    """Verdict last (before the columns step)."""
    t = text.rstrip()
    return bool(t) and t[-1] in VERDICTS and not text.startswith(" ")


def is_evidence(text):
    return text.startswith("  ") and text.strip() != ""


def block(rows, i):
    """The evidence rows under the test row i."""
    j = i + 1
    while j < len(rows) and is_evidence(inner(rows[j])):
        j += 1
    return list(range(i + 1, j))


def sound(rows, name):
    for i, row in enumerate(rows):
        text = inner(row)
        if not text.startswith("Sound UE10"):
            continue
        if text[18:].startswith("no answer"):
            return rows
        verdict = text.rstrip()[-1]
        rows[i] = frame(row, ("Sound UE10".ljust(18) + "memory").ljust(len(text) - 1) + verdict)
        drop = {"not tested: interrupt, needs VIA2", "not tested: sample rate, needs VIA1"}
        swap = {"not tested: interrupt, sample rate": "not tested: tone",
                "not tested: address lines, interrupt, sample rate": "not tested: address lines, tone"}
        ev = block(rows, i)
        kept = []
        for j in ev:
            t = inner(rows[j]).strip()
            if t in drop:
                continue
            if t.startswith("interrupt never arrives") or t.startswith("plays no sample"):
                sys.exit(f"{name}: a sound line M7 removes, in a case it keeps")
            t = swap.get(t, t)
            kept.append(frame(rows[j], ("  " + t).ljust(len(inner(rows[j])))))
        gone = len(ev) - len(kept)
        rows[i + 1:i + 1 + len(ev)] = kept
        blank = "║ " + " " * 60 + " ║"
        for _ in range(gone):
            rows.insert(37 - gone, blank)       # before the RAM zone's rule
        return rows
    return rows


def rows_step(rows, name):
    if len(rows) != 42:
        sys.exit(f"{name}: {len(rows)} rows, expected 42")
    for r in range(29, 37):
        if inner(rows[r]).strip():
            sys.exit(f"{name}: row {r} is not blank")
    return rows[:29] + rows[37:]


def columns(rows, name):
    for i in range(3, 29):
        text = inner(rows[i])
        if is_test(text):
            t = text.rstrip()
            v, at = t[-1], len(t) - 1
            new = v + " " + text[:18] + text[18:at].rstrip()
            if len(new) > len(text):
                sys.exit(f"{name}: row {i} does not fit with its verdict first")
            rows[i] = frame(rows[i], new.ljust(len(text)))
        elif is_evidence(text):
            if not text.endswith("  "):
                sys.exit(f"{name}: row {i}, an evidence line with no room at its end")
            rows[i] = frame(rows[i], "  " + text[:-2])
    return rows


def came(rows, name):
    for i in range(3, 29):
        text = inner(rows[i])
        if not (text[:1] in VERDICTS and text[1:2] == " " and text[2:3] != " "):
            continue
        ev = [inner(rows[j]) for j in range(i + 1, 29)]
        under = []
        for t in ev:
            if not t.startswith("    ") or not t.strip():
                break
            under.append(t)
        if not any("came and went:" in t for t in under):
            continue
        if text[2:].startswith("Main RAM") and any("in the cell test" in t for t in under):
            continue
        rows[i] = frame(rows[i], "~" + text[1:])
    return rows


def title(rows, name):
    text = inner(rows[1])
    if not text.startswith("SE/30 DIAG 0.6"):
        sys.exit(f"{name}: title {text!r}")
    left = "SE/30 DIAG 0.7  Interrupt button: screen patterns"
    right = text[text.index("PASS"):].rstrip() if "PASS" in text else ""
    width = len(text) - len(right)
    if len(left) >= width:
        sys.exit(f"{name}: the title and PASS overlap")
    rows[1] = frame(rows[1], left.ljust(width) + right + " " * (len(text) - width - len(right)))
    return rows


STEPS = {"sound": sound, "rows": rows_step, "columns": columns, "came": came, "title": title}


def main(argv):
    if len(argv) < 2 or argv[1] not in STEPS:
        sys.exit(__doc__)
    step = STEPS[argv[1]]
    paths = [os.path.join(CASES, n + ".case") for n in argv[2:]] or sorted(glob.glob(os.path.join(CASES, "*.case")))
    for path in paths:
        with open(path, encoding="utf-8") as f:
            text = f.read()
        head, sep, screen = text.partition("---\n")
        if not sep:
            sys.exit(f"{path}: no ---")
        rows = screen.rstrip("\n").split("\n")
        rows = step(rows, os.path.basename(path))
        with open(path, "w", encoding="utf-8") as f:
            f.write(head + sep + "\n".join(rows) + "\n")


if __name__ == "__main__":
    main(sys.argv)
