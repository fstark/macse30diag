# M7 Real SE/30, fixes from the first runs — Implementation Plan

Design: [REAL_DESIGN.md](REAL_DESIGN.md)
Spec: [REAL.md](REAL.md)

| Phase | Description | Status |
|-------|-------------|--------|
| 1 | The build on Linux, the bench's new functions, scc-clock, make probe retired | **Done** |
| 2 | The tone timed by the ROM | **Done** |
| 3 | The 8×10 font and 34 rows | **Done** |
| 4 | The verdict first | **Done** |
| 5 | `~` for a test that came and went | **Done** |
| 6 | ADB: the held reply collected | **Done** |
| 7 | The cell test on every bit | **Done** |
| 8 | The clock chip's line, the title 0.7 and its hint | **Done** |
| 9 | The interrupt button's patterns | **Done** |
| 10 | For the real SE/30, and the picture | **Done** |
| 11 | Runs on the real SE/30 | `Fred` |

Build gate: `make`
Test gate:  `make test`

From phase 1 on, both run with no variables on Fred's Linux machine (`local.mk`). Case counts at the fences: 83, 81, 81, 81, 81, 82, 83, 83, 85.

## Implementation notes

- Phase 1: `tools/bench.py` run by itself still uses `mame` unless `MAME` is set; `make test` passes `local.mk`'s.
- Phase 6: before the fix `adb-held` failed with `× ADB UL11 controller`, `interrupt to VIA1 PB3 stays on`, `not tested: keyboard, mouse`: the board's own symptom of the first run. `adb_report` follows `adb_test` (`40006678`, `4000680c`).
- Phase 9: the rings are drawn by testing each dx against 4(r±½)² − 4dy² in integers, simpler than the design's `isqrt`, same pixels. The captions moved from rows 16-17 to 14-15 after viewing the grid: there they sit between two grid lines (141-160) instead of across the centre line; design and `pattern-4` changed with them. `press_at` worked as designed: `pattern-4` passes, so the registers were set.
- After the run (Fred, 2026-11-29): pattern 1 redrawn as Fred asked, from a mock of 42- and 28-pixel squares: the edge pixels white, a black frame one pixel in, 28-pixel squares from the frame, mirrored about the centre. No square size fits both halves (254 by 169 pixels): after mocks, Fred kept every square 28 by 28 and the pixels left in the middle as solid centre bars, 6 pixels wide (x 253-258) and 4 high (y 169-172). The first caption line cuts the grid line at y 141 under the text.
- After the run (Fred, 2026-11-29): pattern 5, the video shift register's staircase, from Fred's drawing and a mock; MAME's picture equals the mock pixel for pixel (`docs/m7-real/pattern-5.png`). The 74LS166's pins and order from TI's datasheet (p. 2-529). Bold text was tried first, then dropped (Fred): a stuck pin cuts every letter at its pixel, so each label is shifted instead, its glyphs' blank column 7 on its own pin's pixel; checked on MAME's picture (no stroke of label k on pixel k, both halves) and on a simulated pin stuck black. The chip's position on the board is open point 28. `pattern-4` and `pattern-back` changed with it; pattern 5 has no case (`screen.py` cannot read text off the rows).

Phases 1 to 10 done 2026-11-29, commits `1d5464a`..`7f1729a`; the docs before them `7b65ca8`.

---

## Phase 11 — Runs on the real SE/30

- Flash: `build/simm/uc1.bin` to `uc4.bin` (`make simm`).
- Look at: every line ✓ (design 6.1's screen, all ✓, `date before 1989` only if the date is wrong); the text readable at arm's length, the frame unbroken; one beep at the first pass.
- Then the interrupt button: patterns 1 to 5, the sixth press back to the report, the passes going on; the 74LS166's position printed on the board (open point 28).
- Answers: the rows of design 9.5.
- Ends when: every line ✓ on the healthy SE/30 over 10 passes, and the patterns come and go.
