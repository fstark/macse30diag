# M4 SCC and SCSI — Implementation Plan

Done on 2026-11-21, commits `82ab46b` (phase 1) to the phase 5 commit. The phases and the expected screens are in git history (commit `091bf13`); the code and `tests/cases/` are the truth.

Design: [SCC_SCSI_DESIGN.md](SCC_SCSI_DESIGN.md)
Spec: [SCC_SCSI.md](SCC_SCSI.md)

| Phase | Description | Status |
|-------|-------------|--------|
| 1 | One walk for every chip: access through rd/wr; bench faults for the SCC and SCSI | Done 2026-11-21 |
| 2 | The serial chip: reset, registers, its line | Done 2026-11-21 |
| 3 | The serial chip: clock, interrupt, loopback | Done 2026-11-21 |
| 4 | The SCSI chip: registers and bus lines | Done 2026-11-21 |
| 5 | Docs, for the real SE/30, and the picture | Done 2026-11-21 |

Build gate: `make`
Test gate:  `make test`

## Implementation notes

**Phase 1** (2026-11-21):

- `struct chip` as the reviewed design §4, with `found` and `more`: the VIA's found text and its timer and interrupt lines moved from `walk.c` to `via.c` (`via_found`, `via_more`). `walk_evidence` draws what is common.
- Every walk access now goes through the probes (M2 probed only the first ones): a bus error anywhere in the walk is `no answer`.
- The 42 earlier cases pass unchanged but for the title: the VIA lines, counts and timings are exactly M2's.
- The bench's SCC and SCSI faults are in `tests/bench.lua`.

**Phase 2** (2026-11-21):

- **`scc-ab` dropped, A/B not injectable.** A read tap can make channel A's control port read channel B's, even with the pointer bookkeeping, but a real broken A/B line moves the writes too: with reads alone, the ROM's first probe never sees its own value and the case reads `no answer`. Moving the writes in MAME would land them in the wrong register, since the two channels share one register pointer (`z80scc.cpp:2313-2320`). A/B joins D/C as not injectable; both checks run on the good path in every case. `scc_alias_ab` is gone from the bench.
- `walk_evidence` writes `not tested: data lines` alone when a chip has nothing else to leave untested (the SCC in this phase).
- `scc_reset` is called at the start of `c_main`, before the VIA tests.
- 44 cases pass (42 + `scc-stuck`, `scc-silent`).

**Phase 3** (2026-11-21):

- MAME's loopback, clock and interrupt all worked at the first execution: the clock reads `3.68 MHz` (MAME's timer runs at 501 Hz), the three new cases give their rows, and the VIA1-failed cases show `registers, interrupt, loopback ✓` and `not tested: clock, needs VIA1`.
- **The waits are counted in reads of the chip's status** (2 000 for a tick or the interrupt, 10 000 for a loopback byte), not in VIA1 time: only the clock needs VIA1, as the review asked.
- **`VIA_TICKS` recalibrated to 8 025** (from 8 011): sharing the VIA's counter reader with `scc.c` (`via_counter`, no longer inlined) moved MAME's count over the loop by 14. The design defines `VIA_TICKS` as MAME's own count; the clean screen reads 783 kHz again. Two derived values moved by 1 kHz: `via1-timers-differ` and `via2-rate` read 1183 kHz (was 1184), and timer 1 783 kHz (was 784). The count is read from MAME's memory (`r1.t2`), not guessed.
- **Time**: the report ends at 0.970 s of emulated time (0.915 s before): the serial tests take about 55 ms. `SECONDS` stays 2.
- 47 cases pass.

**Phase 4** (2026-11-21):

- All 53 cases passed at their first execution: the 6 SCSI cases, and every earlier one with the SCSI line. The VIA counts did not move this time.
- **One wording fix, found by looking at the picture**: with a single line on, the advice reads `if it stays on, it is` / `stuck on; then the shorts are tested too` (the design had only the plural). `scsi-unterminated` expects the singular.
- The bus result keeps up to 6 pairs (`pair_a`, `pair_b`) and the lines that stay off; the line names and their DB-25 pins are tables in `scsi.c`.
- **Time**: the report ends at 0.974 s of emulated time: the SCSI test takes about 4 ms. `SECONDS` stays 2.

**Phase 5** (2026-11-21):

- `docs/SPEC.md`:
  - a dated M4 block of decisions;
  - the SCC and SCSI rows of the hardware facts;
  - open points 20 to 22;
  - nine rows in "For the real SE/30", and the row "The SCC after power on" answered by the reset;
  - M4 marked done.
- `docs/STYLE.md`: a chip entry's `rd`/`wr`, walk registers and masks, line names, `found` and `more`. `AGENTS.md`: the new faults. `GLOSSARY.md`: "Terminated".
- `docs/m4-scc-scsi/clean.png` saved and looked at.
- `make test` passes in the repo and in a clean clone (53 of 53). `make run MAMEFLAGS="-str 3"` exits by itself.
