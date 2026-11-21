# M2 VIAs — Implementation Plan

Done on 2026-11-21, commits `ffbfeb7` (phase 1) to the phase 5 commit. The phases and the expected screens are in git history (commit `0b737f7`); the code and `tests/cases/` are the truth.

Design: [VIAS_DESIGN.md](VIAS_DESIGN.md)
Spec: [VIAS.md](VIAS.md)

| Phase | Description | Status |
|-------|-------------|--------|
| 1 | C runtime: workspace, vectors, exception handler, C summary | Done 2026-11-21 |
| 2 | The register walk: answer, register lines, data lines | Done 2026-11-21 |
| 3 | VIA timers and their clock | Done 2026-11-21 |
| 4 | VIA interrupts, the exception case, the whole report | Done 2026-11-21 |
| 5 | Docs, for the real SE/30, and the picture | Done 2026-11-21 |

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

**Phase 5** (2026-11-21):

- `docs/STYLE.md` gains a C section (the build, no `.data`, `volatile`, `diag.h`, the ABI of the assembly calls, chips as table entries, bounded waits) and the bench's lane rules.
- `docs/SPEC.md`:
  - a dated M2 block of decisions;
  - the VIA rows of the hardware facts, cited;
  - open point 4 updated, 16 and 17 added;
  - six rows in "For the real SE/30";
  - M2 marked done.
- `AGENTS.md` names the fault functions and `{SYM name}`.
- `docs/m2-vias/clean.png` saved and looked at: frame whole, text sharp, both VIA lines `registers, interrupt, timer 8011  OK`.
- `make test` passes in the repo and in a clean clone (28 of 28). `make run MAMEFLAGS="-str 3"` exits by itself.
