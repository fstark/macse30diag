# M2 VIAs — Implementation Plan

Design: [VIAS_DESIGN.md](VIAS_DESIGN.md)
Spec: [VIAS.md](VIAS.md)

| Phase | Description | Status |
|-------|-------------|--------|
| 1 | C runtime: workspace, vectors, exception handler, C summary | Done 2026-11-21 |
| 2 | The register walk: answer, register lines, data lines | Done 2026-11-21 |
| 3 | VIA timers and their clock | Done 2026-11-21 |
| 4 | VIA interrupts, the exception case, the whole report | Done 2026-11-21 |
| 5 | Docs, for the real SE/30, and the picture | |

Build gate: `make`
Test gate:  `make test`

## Implementation notes

**Phase 1** (2026-11-21):

- The C entry point is `c_main`, not `main`: GCC warns (`-Wmain`, an error with `-Werror`) about a `main` that does not return `int`.
- C objects are built as `build/NAME_c.o`: `text.c` and `text.S` would both make `build/text.o`.
- The vectors 3 to 31 have named stubs `exc_N`, 32 to 255 an 8-byte stub each from `exc_stubs`.
- `report.S` keeps M1's summary code only for the video RAM fault path, where the count is 1 or 2 and the report stops: `s_no_fault` and `s_no_more` are gone from it.
- All 13 M1 cases pass with the title 0.2; `clean` and `rom-bit` now get their summary from C.
- The exception handler is exercised by the case `exception` in phase 4.

**Phase 2** (2026-11-21):

- All 7 new cases and the 13 earlier ones passed at their first execution. In `via2-rs3`, register 12 read through the alias did not match `0x28`: RS3 is the only line.
- `chip_reg(c, n)` (an inline function in `diag.h`) gives a register's address; the VIA table is one macro, `VIA_TABLE`, used twice.
- The bench's VIA read faults put the changed byte on every lane; `via_write` changes only the lane `mem_mask` selects.
- The probes' variables and the handlers' (`probe_sp`, `irq_count`, `probe_active`, `irq_levels`) are in `crt.S`'s `.bss`.
- `probe_write8` ends its write with a `nop`, so that a bus error on the write comes while `probe_active` is set (the 68030 may go on while a write is pending).

**Phase 3** (2026-11-21):

- **Calibration**: 16 384 turns gave `t2` = 6 565; `LOOP_N` is 20 000, which gives E1 = 8 011, E2 = 8 011, T1 (VIA1's `t1`) = 8 013. `VIA_TICKS` = 8 011.
- **Time**: the report now ends at 0.907 s of emulated time (0.885 s in M1): the two loops and the C code take about 22 ms. `SECONDS` stays 2.
- `struct result` gains `other_name`, the other VIA's name for `timer counts N per loop, VIA2 counts M`; the timer lines are chosen by flags `WHY_*` in `timer_why`.
- When both timers of a VIA stop, both `does not count` lines are printed (the design's first-failing rule would print only timer 1's, and then test the interrupt with a stopped timer 2).
- All 24 cases passed: the 4 new ones and the 20 earlier ones in their phase 3 form.

**Phase 4** (2026-11-21):

- **Measured again**: E1, E2 and T1 did not move (8 011, 8 011, 8 013). The report ends at 0.908 s of emulated time; `SECONDS` stays 2.
- **Missed in phase 2, done here**: `bench.py` applies `rom_long` to its copy of the image for `{CRC_RD}`, and `rom_long` refuses an address that is not a multiple of 4. Until then `exception` failed on row 4 only: its CRC was computed without the tap.
- Vector 31 (level 7, the interrupt switch) keeps its exception stub; 25 to 30 lead to `irq`.
- `via_interrupt` is both VIAs' `extra`, called through the table (`jsr (%a0)` in `main.c`'s code), which is what the case `exception` taps.
- All 28 cases pass, at the first execution once the bench was fixed. The pictures of `exception` and `many` were looked at.

---

## The expected screens

Cases are written as in M1: `fault:` lines, `---`, 42 rows; rows 0, 2, 39, 41 the frame; every other row `║ ` + 60 columns + ` ║`. Below, the 60 columns. Rows not listed are empty.

**`clean`**, final form (phase 4):

| Row | Text |
|---|---|
| 1 | `SE/30 DIAG 0.2` |
| 3 | `CPU and ROM       code is running                         OK` |
| 4 | `ROM checksum      {STORED}                                OK` |
| 5 | `Video RAM         64K                                     OK` |
| 6 | `VIA1              registers, interrupt, timer E1        OK` |
| 7 | `VIA2              registers, interrupt, timer E2        OK` |
| 40 | `No fault. Nothing more is tested in this version.` |

The VIA lines are written with the count in place, the verdict ending at column 59: with a 4-digit count, `registers, interrupt, timer 7834` then 8 spaces, then `OK`.

Earlier forms of the VIA OK line: phase 2 `VIA1              registers` + spaces + `OK`; phase 3 `VIA1              registers, timer E1` + spaces + `OK`.

**FAIL and NO ANSWER lines** (the same in every phase):

- `VIAn              registers, timers, interrupt          FAIL`, when `t2` was not measured;
- `VIAn              registers, interrupt, timer N` + spaces + `FAIL`, when it was (phase 3 on; phase 3 writes `registers, timer N`);
- `VIAn              registers, timers, interrupt     NO ANSWER`.

**The other cases**: the rows that differ from `clean`. "VIA1 FAIL" is the FAIL line above, the found text as stated.

| Case | Row | Text |
|---|---|---|
| `rom-bit` | 4 | `ROM checksum      {CRC_RD}, expected {STORED}           FAIL` |
| | 40 | `1 fault. Nothing more is tested in this version.` |
| `via1-stuck-0` | 6 | VIA1 FAIL, not measured |
| | 7 | `  data bit 5 reads 0 whatever is written` |
| | 8 | `  not tested: timers, interrupt` |
| | 9 | the VIA2 line of `clean` |
| | 40 | `1 fault. Nothing more is tested in this version.` |
| `via2-stuck-1` | 7 | VIA2 FAIL, not measured |
| | 8 | `  data bit 3 reads 1 whatever is written` |
| | 9 | `  not tested: timers, interrupt` |
| | 40 | `1 fault. …` |
| `via1-invert` | 6 to 9, 40 | as `via1-stuck-0`, row 7 `  data bit 0 does not follow writes` |
| `via2-short` | 7 to 9, 40 | as `via2-stuck-1`, row 8 `  data bits 2 and 6 move together` |
| `via1-rs0` | 6, 9, 40 | as `via1-stuck-0` |
| | 7 | `  register line RS0 has no effect` |
| | 8 | `  not tested: data lines, timers, interrupt` |
| `via2-rs3` | 7, 40 | as `via2-stuck-1` |
| | 8 | `  register line RS3 has no effect` |
| | 9 | `  not tested: data lines, timers, interrupt` |
| `via2-silent` | 7 | `VIA2              registers, timers, interrupt     NO ANSWER` |
| | 40 | `1 fault. …` |
| `via2-timer-stopped` | 7 | VIA2 FAIL, not measured |
| | 8 | `  timer 2 does not count` |
| | 9 | `  not tested: interrupt` |
| | 40 | `1 fault. …` |
| `via1-timers-differ` | 6 | VIA1 FAIL, timer E1+4096 |
| | 7 | `  timer 1 counts T1, timer 2 counts E1+4096` (T1: VIA1's `t1` in `clean`, recorded in phase 3) |
| | 8 | the VIA2 line of `clean` |
| | 40 | `1 fault. …` |
| `via2-rate` | 7 | VIA2 FAIL, timer E2+4096 |
| | 8 | `  timer counts E2+4096 per loop, expected about E1` |
| | 40 | `1 fault. …` |
| `via-clocks-differ` | 6 | VIA1 FAIL, timer E1 |
| | 7 | `  timer counts E1 per loop, VIA2 counts E2+512` |
| | 8 | VIA2 FAIL, timer E2+512 |
| | 9 | `  timer counts E2+512 per loop, VIA1 counts E1` |
| | 40 | `2 faults. Nothing more is tested in this version.` |
| `via1-irq-never` | 6 | VIA1 FAIL, timer E1 |
| | 7 | `  interrupt never arrives` |
| | 8 | the VIA2 line of `clean` |
| | 40 | `1 fault. …` |
| `via2-irq-stuck` | 7 | VIA2 FAIL, timer E2 |
| | 8 | `  interrupt stuck on` |
| | 40 | `1 fault. …` |
| `exception` | 4 | as `rom-bit`: the tap changes the image step 2 reads |
| | 6, 7 | empty |
| | 40 | `Stopped: exception 11 at 4003 F000` |
| `many` | 4 | as `rom-bit` |
| | 6 to 8 | as `via1-stuck-0` |
| | 9 | `VIA2              registers, timers, interrupt     NO ANSWER` |
| | 40 | `3 faults. Nothing more is tested in this version.` |
| M1's video RAM cases | 1 | `SE/30 DIAG 0.2`; otherwise as in M1 |

E1, E2, T1 are numbers measured in phase 3 and written into the case files; E1+4096 and the like are computed then. In the faults, `via_high_add(v, reg, -16)` moves the high byte down by 16, which adds 4096 to the count.

---

## Phase 1 — C runtime

The workspace, the vectors and C, with nothing new on the screen: every M1 case passes with the title 0.2, the summary now drawn by C when video RAM passed.

### 1.1 — Build

- `Makefile`: `CSRCS := src/main.c src/text.c src/lib.c`, the C flags and the link with `libgcc.a` of design §8; `$(B)/%.o: src/%.c src/diag.h`. `SRCS` gains `src/crt.S`.
- `src/rom.ld`: region `WS`, `.bss (NOLOAD)` with `_bss_start`, `_bss_end`; `ASSERT(SIZEOF(.data) == 0)`; `ASSERT(_bss_end <= 0xFE007000)`.
- `src/hw.inc`: `STACK_TOP = 0xFE008000`, `STACK_LOW = 0xFE007000`.

### 1.2 — Vectors and the exception handler (`src/start.S`)

- The vector table: 0 `0`, 1 `start`, 2 `buserr`, then `exc_3` … `exc_255`, with 25 to 30 as `exc_N` for now (phase 4 points them at `irq`).
- `exc_N`: `move.w #N,%d0 ; bra exception`, made with `.rept`/`.irp` or a gas loop.
- `exception`: design §5.1. Strings `s_stopped` ("Stopped: exception "), `s_at` (" at "), `s_blank` (60 spaces) in `report.S`.
- `buserr`: for now `move.w #2,%d0 ; bra exception` (phase 2 adds the probe).

### 1.3 — `src/crt.S`

`c_entry` (design §5.1), `text_at`, `set_ipl`, `stop`, `busy_loop`. `text_at` saves `%d2 %a2 %a5 %a6`, sets `CUR = TEXT0 + row*512 + 2 + col`, `%a0 = s`, `CALL1 draw_text`, restores, `rts`.

### 1.4 — C (`src/diag.h`, `src/lib.c`, `src/text.c`, `src/main.c`) and `report.S`

- `diag.h` as design §4 (the walk and VIA parts may wait for phase 2).
- `lib.c`: `memset`, `memcpy`.
- `text.c`: `put_str`, `put_dec`, `report_line`, `evidence`, `summary` (design §6, the three counted forms).
- `main.c`: `main(int rom_fault)`: `summary(rom_fault); stop();`.
- `report.S`: title `SE/30 DIAG 0.2`. With no video RAM fault: draw rows 3, 4, 5 and `bra c_entry`, no summary. With a fault: as M1.

### 1.5 — MAME cases

Every M1 case with row 1 `SE/30 DIAG 0.2`; otherwise unchanged.

### Fence

- [ ] `src/crt.S`, `src/diag.h`, `src/lib.c`, `src/text.c`, `src/main.c` exist; `.bss` is in page 1 (`m68k-elf-nm`)
- [ ] `make test` passes, with the 13 M1 cases
- [ ] Commit: `"m2: phase 1 — C runtime"`

---

## Phase 2 — The register walk

### 2.1 — Bench

- `tests/bench.lua`: `via_stuck`, `via_invert`, `via_follow`, `via_alias`, `via_silent`, `via_silent_regs`, `via_high_add`, `via_write`, `rom_long` (design §9). The VIA read faults share one tap per VIA, applied in the order called, as video RAM's. `via_alias` guards its own `space:read_u8` against re-entering the tap.
- `tools/bench.py`: `{SYM name}` replaced from `m68k-elf-nm build/macse30diag.elf`; `{CRC_RD}` computed with `rom_long` applied as well as `rom_flip`.
- `rom_long` refuses an address that is not a multiple of 4.

### 2.2 — Probes (`src/crt.S`, `src/start.S`)

`probe_read8`, `probe_write8`, `probe_fault`, and `buserr` as design §5.1. `irq_count`, `irq_levels`, `probe_active`, `probe_sp` in `.bss`.

### 2.3 — The walk (`src/walk.c`, `src/via.c`)

- `Makefile`: `CSRCS` gains `src/walk.c` and `src/via.c`.
- `via.c`: `via1_chip` and `via2_chip`, `__attribute__((aligned(4)))` (`extra` = a function that does nothing until phase 4; base `0x50F00000` and `0x50F02000`; stride `0x200`; levels 1, 2; walk 6, far 8; `set` {6, 0x28}, {7, 0x88}, {14, 0x87}; `lines` {0, 6, 7}, {1, 12, 14}, {2, 2, 6}, {2, 3, 7}, {3, 6, 14}; undo {14, 0x07}).
- `walk.c`: `walk` (design §5.3) and `chip_report` (design §6: the line with found text `registers`, the evidence lines of the register and data lines and NO ANSWER).
- `main.c`: walk both VIAs, `chip_report` both, the summary.

### 2.4 — MAME cases

`clean` (phase 2 form) and `rom-bit` with the VIA lines; `via1-stuck-0`, `via2-stuck-1`, `via1-invert`, `via2-short`, `via1-rs0`, `via2-rs3`, `via2-silent`. Check `via2-rs3`: register 12 reads T1's low counter through the alias, which could match `0x28` by chance; if so, record it in the notes and pick RS2 instead.

### Fence

- [ ] `walk`, `chip_report`, the probes, the VIA table
- [ ] `make test` passes, with the M1 cases and the 7 new ones
- [ ] Commit: `"m2: phase 2 — the register walk"`

---

## Phase 3 — VIA timers and their clock

### 3.1 — `via_timers` (`src/via.c`)

Design §5.4: one VIA after the other, the instruction cache on in `busy_loop` (design §5.1). `LOOP_N`: start at 16 384, measure `t2` in `clean`, and set `LOOP_N` so `t2` is between 6 000 and 12 000. `VIA_TICKS` = VIA1's `t2` then. Record `LOOP_N`, E1, E2, T1 and the emulated time of `via_timers` in the notes.

### 3.2 — Report

The found text `registers, timer N`; the timer evidence lines and `  not tested: interrupt` (design §6).

### 3.3 — MAME cases

`clean`, `rom-bit` and the 7 cases of phase 2 (phase 3 form of the OK line), `via2-timer-stopped`, `via1-timers-differ`, `via2-rate`, `via-clocks-differ`, with the numbers measured.

### Fence

- [ ] `via_timers`, `LOOP_N`, `VIA_TICKS`
- [ ] `make test` passes, with the 4 new cases and every earlier one
- [ ] Commit: `"m2: phase 3 — VIA timers and their clock"`

---

## Phase 4 — VIA interrupts, the exception case, the whole report

### 4.1 — Handler (`src/start.S`)

`irq` (design §5.1); vectors 25 to 30 point at it.

### 4.2 — `via_interrupt` (`src/via.c`)

Design §5.5, as both VIAs' `extra`. `main.c` calls `extra` through the table for each VIA after `via_timers`.

### 4.3 — Report

The found text `registers, interrupt, timer N`; the interrupt evidence lines.

### 4.4 — MAME cases

Measure E1, E2 and T1 again: phase 4 changes code that runs before the timers. If they moved, update every case's numbers and say so in the notes. Then `clean` and `rom-bit` (final), and every phase 2 and phase 3 case with the final found text; `via1-irq-never`, `via2-irq-stuck`, `exception`, `many`. Measure the emulated time to the summary; raise `SECONDS` in `tools/bench.py` if it passes half of it.

### Fence

- [ ] `irq`, `via_interrupt`
- [ ] `make test` passes, with every case of "The expected screens"
- [ ] Commit: `"m2: phase 4 — VIA interrupts and the whole report"`

---

## Phase 5 — Docs, for the real SE/30, and the picture

- `docs/STYLE.md`: C (design §4): the flags, `volatile`, no `.data`, the ABI of the assembly calls, `diag.h`.
- `docs/SPEC.md`:
  - **Hardware facts used**: the VIA rows of design §2, cited.
  - **Decisions**: the M2 decisions of VIAS.md, dated.
  - **Open points**: 4 (bus error or float) now handled in the code, still open on a board; add 16 (the 6522 reset values, from the datasheet) and 17 (the VIA addresses and bus lanes, from the Guide to the Macintosh Family Hardware).
  - **For the real SE/30**: the 5 rows of design §9.
  - **Milestones**: M2 done.
- `AGENTS.md`: the fault functions (`tests/bench.lua`) and `{SYM name}`.
- Save `build/cases/clean/screen.png` as `docs/m2-vias/clean.png`; look at it.
- `make test` in a clean clone; `make run MAMEFLAGS="-str 3"`.

### Fence

- [ ] The docs are changed, `docs/m2-vias/clean.png` exists and was looked at
- [ ] `make test` passes, in the repo and in a clean clone
- [ ] Commit: `"m2: phase 5 — docs, for the real SE/30, and the picture"`
