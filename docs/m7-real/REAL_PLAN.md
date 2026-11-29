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

---

## Phase 1 — The build on Linux, the bench's new functions, scc-clock, make probe retired

The fence first: `make test` green on this machine before anything else changes.

### 1.1 — Makefile, .gitignore, local.mk, bench.py

- `Makefile`: `CROSS ?= $(if $(shell command -v m68k-elf-gcc),m68k-elf-,m68k-linux-gnu-)`; `NM ?= $(CROSS)nm`; `-include local.mk` right after; the test rule runs `NM=$(NM) MAME=$(MAME) $(PYTHON) tools/bench.py`. The `probe` target, `PROBE_*`, `main_probe_c.o` go.
- `tools/bench.py`: `NM` from the environment, else the first of `m68k-elf-nm`, `m68k-linux-gnu-nm` on the PATH (`shutil.which`).
- `.gitignore`: `altrom/`, `local.mk`. `local.mk` (not committed): `MAME = $(HOME)/Development/mame0289/macse30`.
- `src/probe.c` goes; `src/main.c` loses `#ifdef PROBE`; `src/diag.h` loses `probe_main`. `docs/probe/PROBE.md`: a line saying `make probe` was retired in M7 and its code is in commit `d9364ef`.

### 1.2 — bench.lua

- `via_force_first(v, reg, bit, x, n)`: as `via_force`, on the first `n` reads of `reg` that reach it (a counter in the closure).
- `press_at(t)`: a frame notifier (kept in the global table) that, the first time `manager.machine.time` passes `t`: `cpu = manager.machine.devices[":maincpu"]`; `sp, sr, pc` from `cpu.state["SP"|"SR"|"PC"].value`; writes at `sp - 8` SR (16 bits), PC (32), `0x007C` (16) with `space():write_u16`/`write_u32`; then SP = `sp - 8`, SR = `(sr & ~0xC000) | 0x2700`, PC = the long at `0x4000007C`. Not used before phase 9.

### 1.3 — scc-clock

`tests/cases/scc-clock.case`: `fault: scc_write(0, 0x1C, 0x65)`; `4.28` becomes `1.04` (two places). Design 9.2.

### Fence

- [ ] `make` and `make test` with no variables: 83 of 83; `make probe` is gone
- [ ] Commit: `"m7: phase 1 — the build on Linux, the bench's new functions, scc-clock"`

---

## Phase 2 — The tone timed by the ROM

### 2.1 — relayout.py, step `sound`; the cases

Create `docs/m7-real/relayout.py STEP [CASE…]` (all of `tests/cases/` by default): rewrites each case's screen in place, one step per call. Step `sound`, on today's layout (42 rows, verdict last): the table of design 9.1; the rows under a removed line move up, a blank row comes in at row 36. Run it. `git rm tests/cases/sound-irq.case tests/cases/sound-stopped.case`; `tests/bench.lua`: `asc_stopped` goes.

### 2.2 — The ROM

`src/sound.c`: `interrupt_rate`, `wait_status`, `drain`'s use in the rate, `RATE_*`, `EXPECTED`, `SAMPLES`, `put_khz` go; `tone(int timed)` as design 5.6, both ways; `sound_test` calls it when `play && !r->flags`; `sound_report` as design 6.2. `src/diag.h` `struct sound_result`: `irq_why`, `rate_why`, `rate10` go.

### Fence

- [ ] `make test`: 81 of 81
- [ ] Commit: `"m7: phase 2 — the tone timed by the ROM"`

---

## Phase 3 — The 8×10 font and 34 rows

### 3.1 — relayout.py, step `rows`

From 42 rows keep 0-28, check 29-36 blank (else stop with the case's name), then 37-41. Run it.

### 3.2 — The font and the screen reader

- `tools/font.py`: `glyphs()` returns 10 bytes per code (design 5.1; box and bar codes `1-9, 0x11, 0x12`); the generated table says "128 codes of 10 bytes"; the docstring.
- `tools/screen.py`: `ROWS, COLS, TOP = 34, 64, 1`, `CELL_H = 10`; cells matched on 10 rows; the docstring. `tools/bench.py`: the docstring's 42 rows.

### 3.3 — The ROM

- `src/hw.inc`: `ROWSTRIDE 640`, `TEXT0 0xFE008080` (`PIC + LINE`), the comment.
- `src/text.S`: `draw_char` (×10 index, 10 lines), `column` (`mulu.w #ROWSTRIDE`), `frame` (`moveq #33,%d2`), `frame_rows` (`.rept 28`; comments: rows 3 to 30, 31, 32, 33).
- `src/crt.S` `text_at`: `mulu.w #ROWSTRIDE,%d0`.
- `src/start.S` `exception`: `TEXT0+32*ROWSTRIDE+2` (twice). `src/report.S`: `AT 32, 0` for the summary.
- `src/diag.h`: `ROW_LAST 28`, `ZONE_RULE 29`, `ZONE_ROW 30`, `ROW_SUMMARY 32`, the comment.

### Fence

- [ ] `make test`: 81 of 81, screens of 34 rows
- [ ] Commit: `"m7: phase 3 — the 8x10 font and 34 rows"`

---

## Phase 4 — The verdict first

### 4.1 — relayout.py, step `columns`

Design 6.1: a test's line (its last non-space character inside the frame is `✓`, `×` or `–`) becomes verdict, space, the name field (18), what was found padded or trimmed of spaces to the raw inner length − 20; an evidence line gets two spaces in front and loses two at its end (else stop with the case's name). The title, the zone and the summary rows stay. Run it.

### 4.2 — The ROM

- `src/diag.h`: `COL_VERDICT 0`, `COL_NAME 2`, `COL_FOUND 20`, `COL_EVIDENCE 4`; the verdicts' comment.
- `src/text.c`: `report_row` (verdict, name, found at those columns, found cut at the last column), `evidence` and `and more not shown` at `COL_EVIDENCE`.
- `src/report.S`: rows 3-5: the verdict at column 0, the name at 2, found at 20 (`COL_FOUND 20`); `s_indent`, `s_and`, `s_addr_lines`, `s_addr_line`, `s_not_tested`, `s_bad_cell` start with four spaces.
- `src/keep.c` `came_and_went`: `n <= COLUMNS - COL_EVIDENCE`. `src/cells.c` `cells_report`: the list form when it fits in `COLUMNS - COL_EVIDENCE`, else `SIMMnX: K bits wrong N times in the cell test`. `src/ram.c` `bank_evidence`: the count form past 56 (design 5.3).

### Fence

- [ ] `make test`: 81 of 81
- [ ] Commit: `"m7: phase 4 — the verdict first"`

---

## Phase 5 — `~` for a test that came and went

### 5.1 — relayout.py, step `came`

A test's line whose evidence has `came and went:` gets `~`, unless it is Main RAM with `in the cell test` in its evidence. Run it: `came-went-via`, `two-bits`, `vram-later`, `vram-later-line`.

### 5.2 — The ROM

`src/diag.h`: `V_CAME "~"`. `src/keep.c` `draw_kept`: design 5.4.

### Fence

- [ ] `make test`: 81 of 81
- [ ] Commit: `"m7: phase 5 — ~ for a test that came and went"`

---

## Phase 6 — ADB: the held reply collected

### 6.1 — The case, failing first

`tests/cases/adb-held.case`: `fault: in_code({SYM adb_test}, {SYM adb_report}, function() via_force_first(1, 0, 3, 0, 2) end)`, then the converted screen of `clean.case`. Check with `$(NM) -n build/macse30diag.elf` that `adb_report` follows `adb_test`. Run `tools/bench.py adb-held` before 6.2: it must fail, its ADB line showing `interrupt to VIA1 PB3 stays on`.

### 6.2 — The ROM

`src/adb.c` `adb_test`: design 5.5, in place of the `goto out` on PB3.

### Fence

- [ ] `adb-held` failed before 6.2, as said
- [ ] `make test`: 82 of 82, `adb-int-on` unchanged
- [ ] Commit: `"m7: phase 6 — ADB: the held reply collected"`

---

## Phase 7 — The cell test on every bit

### 7.1 — The case

`tests/cases/ram-bit-cells.case`: `passes: 2`, `fault: ram_stuck(0x00000000, 0x000FFFFF, 5, 1)`; the screen of `cell-a.case` with Main RAM `×` and its evidence: `    SIMM3A: data bit 5 reads 1 whatever is written`, then `    SIMM3A: data bit 5 wrong 1572864 times in the cell test` (design 9.3).

### 7.2 — The ROM

`src/cells.c`: `t.good = 0xFFFFFFFFu`; `bank_mb` without the `!~(b->zero | b->one)` test; `wrong[2][4]` and `bad[2]`, `note(bank, d)` per SIMM; `found()` and `cells_report` from them; the comments (design 5.7).

### Fence

- [ ] `make test`: 83 of 83, `cell-a` and `cell-b` unchanged
- [ ] Commit: `"m7: phase 7 — the cell test on every bit"`

---

## Phase 8 — The clock chip's line, the title 0.7 and its hint

### 8.1 — The cases

`relayout.py title` (design 6.1, every case). `tests/cases/rtc-battery.case`: `    date before 1989: set it; if lost again, battery BT1`.

### 8.2 — The ROM

`src/rtc.c`: the line (design 5.10). `src/report.S`: `s_title` `"SE/30 DIAG 0.7"`, `.globl`; `s_hint` `"Interrupt button: screen patterns"` drawn at row 1, column 16, after the title.

### Fence

- [ ] `make test`: 83 of 83
- [ ] Commit: `"m7: phase 8 — the clock chip's line, the title 0.7 and its hint"`

---

## Phase 9 — The interrupt button's patterns

### 9.1 — The cases

- `tests/cases/pattern-back.case`: `passes: 3`, `fault: press_at(T)` for T = 2.0, 6.0, 7.0, 8.0, 9.0; the screen of `passes-3.case`.
- `tests/cases/pattern-4.case`: `passes: 2`, `fault: press_at(T)` for T = 2.0, 6.0, 7.0, 8.0; 34 rows of 64 spaces but rows 14 and 15: `Pattern 4 of 4: white, for brightness` and `Press the interrupt button to go back to the tests`, each centred (screen column (64 − length) / 2).

### 9.2 — The ROM

- `src/crt.S`: `nmi` (design 4); `screen_frame`; `presses` in `.bss`; `c_entry` pushes `CRC_READ`, then `rom_fault` (`c_main(rom_fault, crc_read)`).
- `src/start.S`: vector 31 `.long nmi`.
- `src/patterns.c` (new, in `CSRCS`): `patterns_poll`, `patterns_redraw`, `isqrt`, the line buffer, the four patterns, the captions (design 5.8).
- `src/text.c`: `zone_text` keeps its texts; `zone_again()` draws them.
- `src/main.c`: `crc_read` kept; `redraw_all()` (design 5.9) registered with `patterns_redraw`; `patterns_poll()` in `c_main` before `one_pass` from the second pass. `src/cells.c`: `if (patterns_poll()) icache(1);` after `zone()` in `sweep`. `src/diag.h`: the interfaces of design 4.

### 9.3 — The pictures

Ad-hoc MAME runs with one, two, three and four `press_at`: `docs/m7-real/pattern-1.png` to `pattern-4.png`, viewed.

### Fence

- [ ] `make test`: 85 of 85
- [ ] The four pictures viewed and saved
- [ ] Commit: `"m7: phase 9 — the interrupt button's patterns"`

---

## Phase 10 — For the real SE/30, and the picture

- `docs/SPEC.md`: decisions of 2026-11-29 (REAL.md); "The report" (34 rows, 8×10, verdict first, `~`, the title's hint, the sample screen of design 6.1); the hardware facts (ADB's held reply, the sound chip on the board, busy_loop, the screen's rows); the Toolchain (Ubuntu's cross tools, MAME 0.289 built from source, `local.mk`); the rows of design 9.5 in "For the real SE/30"; the sample-rate row marked as not measured any more; open points 23 and 26 from the probes; the M7 row's progress.
- `docs/STYLE.md`: `TEXT0 + 640 r`, the summary on row 32, the verdict at column 0, evidence at column 4.
- `AGENTS.md`: 34 rows; `press_at` and `via_force_first` among the bench's functions.
- `GLOSSARY.md`: Verdict (`~`, first), Came and went (`~`), Pattern, Interrupt button.
- `TODO.md` stays Fred's: the items done here marked done.
- `docs/m7-real/clean.png`: MAME's picture of `clean`.

### Fence

- [ ] SPEC.md, STYLE.md, AGENTS.md, GLOSSARY.md updated, the picture saved
- [ ] Commit: `"m7: phase 10 — for the real SE/30"`

---

## Phase 11 — Runs on the real SE/30

- Flash: `build/simm/uc1.bin` to `uc4.bin` (`make simm`).
- Look at: every line ✓ (design 6.1's screen, all ✓, `date before 1989` only if the date is wrong); the text readable at arm's length, the frame unbroken; one beep at the first pass.
- Then the interrupt button: patterns 1 to 4, the fifth press back to the report, the passes going on.
- Answers: the rows of design 9.5.
- Ends when: every line ✓ on the healthy SE/30 over 10 passes, and the patterns come and go.
