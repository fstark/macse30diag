# M6 Passes — Implementation Plan

Design: [PASSES_DESIGN.md](PASSES_DESIGN.md)
Spec: [PASSES.md](PASSES.md)

| Phase | Description | Status |
|-------|-------------|--------|
| 1 | The pass loop, the bench's stop, whole rows, PASS n, the RAM zone's frame; every case at the end of pass 1 | Done 2026-11-21 |
| 2 | Kept captures and tallies, the merge, "came and went", the once-only actions | Done 2026-11-21 |
| 3 | Video RAM's lines in later passes | Done 2026-11-21 |
| 4 | The cell test and its RAM zone | Done 2026-11-21 |
| 5 | For the real SE/30, the docs, and the picture | |

Build gate: `make`
Test gate:  `make test`

## Implementation notes

(Filled in by the executor: where a phase differed from the plan, and why.)

- **Phase 1.** The bench's two taps on `pass_number` and `pass_limit` act only on accesses made from `c_main`'s code (`CURPC` between `c_main` and its end, from `nm -S`): step 3's video RAM test writes and reads those addresses too, and the read tap made its cell test see a bad cell. `make test` takes 26 s (the cases now end at the first summary, about 2 s emulated).
- **Phase 2.**
  - `scsi_first` is `scsi_reset_done`, starting at 0: the image has no `.data` (`rom.ld`), so no variable can start at 1.
  - **A MAME crash, fixed in the bench.** Cases of two passes or more crashed MAME before the picture, now and then (crash reports: `via2_out_a`, then the Lua change notifier, `lua_topointer`). MAME's `add_change_notifier` calls its function through the Lua thread that made it. Once the case script had run, the collector freed that thread, and the next map change crashed MAME. Before M6 the map changed only in pass 1, before any collection; now `ram_test` sets the RAM size code in every pass. `bench.start` keeps the script's thread (`coroutine.running()`).
  - The CURPC state entry is fetched once (`bench.curpc`), not at every tap call.
  - MAME still ends every run with a crash on its way out (exit code 139: `~address_space` frees a Lua reference after the Lua state is closed), as it did before M6. The picture is written by then; the bench ignores the exit code.
- **Phase 3.** As planned; both cases passed on their first run.
- **Phase 4.**
  - **Timing, in MAME:** one 1 MB part takes 5.5 s emulated (a 4 MB slice about 22 s), as the prototype measured. A case of two passes at 8 MB ends at about 26 s emulated, of three passes at about 50 s; `make test` takes 22 s for 83 cases.
  - `cells.c` is built with `-O2` (`Makefile`): under `-Os`, GCC spilled the good-bit mask and the address to the stack inside each sweep, which ran at 7 s per MB. The counting of a wrong read is out of line (`note`) for the same reason.
  - The variable for the RAM pass is `ram_pass`, and the sum that tells a slice found something is `found()`.

---

## Phase 1 — The pass loop and the bench's stop

The fence first: the bench must picture the end of a given pass before the ROM loops, or every case would catch the ROM in the middle of pass 2. Then the screen's new pieces every case shows: the title, `PASS 1`, the zone's divider and first text, the summary.

### 1.1 — The bench

- `tools/bench.py`: the key `passes` (default `"1"`) in `parse`; `case.lua` passes `passes = N`, `pass_addr`, `limit_addr` (from the symbol table: `pass_number`, `pass_limit`) and `seconds = SECONDS + 60 * (N - 1)`; `-str` is `seconds + 10`. Docstring: the `passes:` line.
- `tests/bench.lua`, `bench.start`: a write tap on `pass_addr .. +3` keeps `bench.pass` (the long written); a read tap on `limit_addr .. +3` returns `passes` and, when `bench.pass == passes`, keeps `bench.stop_at`. The frame notifier takes the picture once the time is 0.05 s past `stop_at`, or at `seconds`.
- `bench.lua`: `in_pass(a, b, fn)`, `in_code(lo, hi, fn)`, the wrapping of change functions and the refusal of the direct-tap faults inside a window (design 9.1); `ram_cell(addr, x)`. Unused until phase 2.

### 1.2 — Text and font

- `font/unscii-8.hex`: `02588:FFFFFFFFFFFFFFFF` and `02591:2288228822882288`, from the cited unscii commit; `font/README.md` lists them.
- `tools/font.py`: codes 0x11 `█`, 0x12 `░`, in the docstring.
- `src/diag.h`: `ROW_TITLE 1`, `ROW_LAST 36`, `ZONE_RULE 37`, `ZONE_ROW 38`; `V_FULL "\x11"`, `V_EMPTY "\x12"`; the text.c prototypes of design 4 but the capture (phase 2).
- `src/text.c`: whole rows (design 5.3), `report_begin`, `report_end`, `report_row`, `title_pass`, `zone_frame`, `zone_text`; `summary` ends `The tests repeat until power off.`
- `src/report.S`: `SE/30 DIAG 0.6`.

### 1.3 — The loop

`src/main.c`: `volatile uint32_t pass_number, pass_limit`, global; `c_main` loops as design 5.1, every test run and drawn each pass as in M5 (nothing kept yet), `zone_frame` and `RAM cells: start after the first pass` before pass 1, `title_pass` each pass, the stop after the summary.

### 1.4 — The cases

A script (scratchpad) rewrites every case: title row `║ SE/30 DIAG 0.6` … `PASS 1 ║`, row 37 `╟──…──╢`, row 38 `║ RAM cells: start after the first pass … ║`, summary `… The tests repeat until power off.`, for every case that reaches C. The video RAM cases and `rom-and-vram`: title only (`0.6`, no PASS). `exception`: title, `PASS 1`, zone, its crash row as it is. Each diff is read before it is kept.

### Fence

- [ ] `make test` passes, every case at the end of pass 1
- [ ] `make run MAMEFLAGS="-str 3"` ends by itself
- [ ] Commit: `"m6: phase 1 — the pass loop, the bench's stop"`

---

## Phase 2 — What each test keeps

### 2.1 — The capture

`src/text.c`: `capture_begin(struct capture *)`, `capture_end()`: while open, `report_line`, `report_row` and `evidence` fill the capture and draw nothing. `src/diag.h`: `struct capture`, `struct kept`, `KEPT_LINES`.

### 2.2 — keep.c

`src/keep.c`: `keep(k, now, sticky)` and `draw_kept(k, force)`, design 5.2; the "came and went" line with its two forms and the "no answer in some passes" line (design 6.2). `Makefile`: `CSRCS += src/keep.c`.

### 2.3 — main.c

One `struct kept` per test; each test of a pass: run on this pass's results, capture its report, `keep`, `draw_kept`. `redraw()`. `swim_report` sets `shown` then calls `chip_report`; `ram_report(r, cells_fault)` (0 until phase 4); Main RAM kept with `sticky = 0` until phase 4.

### 2.4 — Once only

`sound_test(..., !toned_once, ...)` and `toned = 1` in later results; `swim_test(via1, !drives_once, r)` and the first `drives` in later results; `rtc_test(via1, !protected_once, r)`; `scsi_first` in scsi.c: RST not driven in later passes, its first finding (`bus_off`, `bus_idle_on` bit RST, pairs with RST) put in each later result.

### 2.5 — MAME cases

At 8 MB; the zone of every case is `RAM cells: start after the first pass` until phase 4.

| Case | Lines | Differences from the base report |
|---|---|---|
| `came-went-via` | `passes: 3`, `fault: in_pass(2, 2, function() via_stuck(1, 3, 0) end)` | base `clean`, `PASS 3`; VIA1 `registers, timers, interrupt ×`, `data bit 3 reads 0 whatever is written`, `not tested: timers, interrupt`, `came and went: failed in 1 of 3 passes, last in pass 2`; `1 fault.` |
| `steady-via` | `passes: 2`, `fault: via_stuck(1, 3, 0)` | base `via1-stuck-0` with bit 3, `PASS 2`; no "came and went" line |
| `two-bits` | `passes: 3`, `in_pass(2, 2, function() via_stuck(2, 1, 1) end)`, `in_pass(3, 3, function() via_stuck(2, 6, 1) end)` | base `via2-stuck-1` (VIA2 fails in pass 3), `PASS 3`; VIA2's lines: `data bit 1 reads 1 whatever is written`, `data bit 6 reads 1 whatever is written`, `not tested: timers, interrupt`, `came and went: failed in 2 of 3 passes, last in pass 3` |
| `once` | `passes: 2`, `fault: in_pass(2, 2, function() scsi_force(4, 7, 0) end)` | base `clean`, `PASS 2`: SCSI ✓, the tone line there |

### Fence

- [ ] `make test` passes, with the four cases
- [ ] Commit: `"m6: phase 2 — what each test keeps, came and went"`

---

## Phase 3 — Video RAM's lines in later passes

### 3.1 — vcheck.S

`src/vcheck.S`: `vcheck`, `vcheck_body`, `vcheck_body_end` and the four helpers after it, design 5.4. `Makefile`: `SRCS += src/vcheck.S`.

### 3.2 — vcheck.c

`src/vcheck.c`: `vcheck_report`, design 6.5: `report_row(5, "Video RAM", "64K in UC6, UC7", …)`, the data pins through `pin_evidence` (UC7 D24-D27, UC6 D28-D31, pins 5, 6, 19, 20), `address line N has no effect`. `Makefile`: `CSRCS += src/vcheck.c`. `main.c`: its kept (ran = 1 at start), captured from pass 2 on, drawn first in each pass and in `redraw`.

### 3.3 — MAME cases

| Case | Lines | Differences from `clean` |
|---|---|---|
| `vram-later` | `passes: 3`, `fault: in_pass(2, 2, function() in_code({SYM vcheck_body}, {SYM vcheck_body_end}, function() vram_stuck(5, 0) end) end)` | `PASS 3`; Video RAM ×; `UC6 pin 6 (D29): reads 0 whatever is written`; `came and went: failed in 1 of 3 passes, last in pass 2`; `1 fault.` |
| `vram-later-line` | `passes: 2`, the same with `vram_alias({9})` | `PASS 2`; Video RAM ×; `address line 9 has no effect`; `came and went: failed in 1 of 2 passes, last in pass 2` |

### Fence

- [ ] `make test` passes, with both cases
- [ ] Commit: `"m6: phase 3 — video RAM's lines in later passes"`

---

## Phase 4 — The cell test

### 4.1 — probe_call

`src/crt.S`: `probe_call`, design 4.

### 4.2 — cells.c

`src/cells.c`: the RAM pass's order of parts, each part from this pass's `rr` (design 5.5); the march under `probe_call` with the instruction cache on; the counts; the zone texts (design 6.4); `cells_slice`, `cells_zone`, `cells_fault`, `cells_report` (design 6.3). `Makefile`: `CSRCS += src/cells.c`. `main.c`: `cells_zone()` before pass 1 and at the start of each pass from the second on; `cells_slice(&rr, redraw)` after the stop check; Main RAM kept with `sticky = cells_fault()`, drawn with `force = cells_fault()`, then `cells_report()`.

### 4.3 — MAME cases

Phase 2 and 3's cases now show the zone after their slices, as design 9.3 gives it; each diff read.

| Case | Lines | Differences from `clean` |
|---|---|---|
| `passes-3` | `passes: 3` | `PASS 3`, every line ✓; zone `RAM cells, pass 1: paused            8.0 of 8 MB  ██████████` |
| `cell-a` | `passes: 2`, `fault: ram_cell(0x00012340, 0x00200000)` | `PASS 2`; Main RAM ×; `SIMM4A: data bit 5 wrong 10 times in the cell test`; zone `RAM cells, pass 1: paused            4.0 of 8 MB  █████░░░░░`; `1 fault.` |
| `cell-b` | `passes: 2`, `fault: ram_cell(0x00402340, 0x00000200)` | as `cell-a`, with `SIMM1B: data bit 1 wrong 10 times in the cell test` |

The zones of the earlier cases: `came-went-via`, `two-bits`, `once`, `vram-later-line` `… 4.0 of 8 MB  █████░░░░░`; `vram-later` `… 8.0 of 8 MB  ██████████`; `steady-via` `RAM cells: not tested: needs Main RAM`.

### Fence

- [ ] `make test` passes, with the three cases
- [ ] Commit: `"m6: phase 4 — the cell test"`

---

## Phase 5 — For the real SE/30, the docs, and the picture

- `docs/SPEC.md`:
  - an M6 decisions block (PASSES.md);
  - rule 5, and the ladder's note on video RAM (its lines in every pass);
  - the example report (`0.6`, `PASS n`, the zone), and the summary row;
  - the M3 decision's row 38 becomes row 36;
  - open point 16: the reset values are the reference in pass 1, and later passes see the values of design 5.2;
  - the hardware facts (four SIMMs at once, the caches);
  - open point 12 answered;
  - the rows of design 9.4 in "For the real SE/30";
  - M6 marked done with the date.
- `GLOSSARY.md`: **Cell test**, **RAM pass** (its own count, on the zone's line, apart from the title's PASS), **Slice** (docs word), **Came and went**.
- `AGENTS.md`: the `passes:` case line, `in_pass`, `in_code`, `ram_cell`.
- `docs/m6-passes/clean.png`: the `passes-3` case's picture (a finished RAM pass); the plan cut down to this table and the notes.

### Fence

- [ ] SPEC.md has the rows, the picture is saved
- [ ] Commit: `"m6: phase 5 — for the real SE/30, and the picture"`
