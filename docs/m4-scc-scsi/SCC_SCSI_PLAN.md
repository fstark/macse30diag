# M4 SCC and SCSI — Implementation Plan

Design: [SCC_SCSI_DESIGN.md](SCC_SCSI_DESIGN.md)
Spec: [SCC_SCSI.md](SCC_SCSI.md)

| Phase | Description | Status |
|-------|-------------|--------|
| 1 | One walk for every chip: access through rd/wr; bench faults for the SCC and SCSI | Done 2026-11-21 |
| 2 | The serial chip: reset, registers, its line | Done 2026-11-21 |
| 3 | The serial chip: clock, interrupt, loopback | Done 2026-11-21 |
| 4 | The SCSI chip: registers and bus lines | Done 2026-11-21 |
| 5 | Docs, for the real SE/30, and the picture | |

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

---

## The expected screens

Cases as before: row 1 `SE/30 DIAG 0.4`; the verdict glyph at column 59. `LINE(name, found, v)` is name, then found from column 18, then the glyph v at column 59.

**`clean`**, final: rows 3-8 as M3's `clean`; 9 `LINE(SCC UG12, registers, interrupt, clock 3.68 MHz, ✓)`; 10 `LINE(SCSI UI12, registers, bus lines, ✓)`; 40 `No fault. Nothing more is tested in this version.`

Earlier forms of the SCC line: phase 2 `LINE(SCC UG12, registers, ✓)`. The SCSI line first appears in phase 4.

**Every earlier case** gets the SCC line (and from phase 4 the SCSI line) of `clean` right after its last row, except the video RAM cases and `exception`, which end before. From phase 3, where VIA1's timer 2 cannot be used (`via1-stuck-0`, `via1-invert`, `via1-rs0`, `many`), the SCC line is `LINE(SCC UG12, registers, interrupt, loopback, ✓)` followed by `  not tested: clock, needs VIA1`.

**The M4 cases** (rows from 9; any other row as `clean`; one fault: row 40 `1 fault. …`):

| Case | Phase | Faults | Rows |
|---|---|---|---|
| `scc-stuck` | 2 | `scc_stuck(3, 0)` | 9 `LINE(SCC UG12, registers, interrupt, clock, loopback, ×)` (phase 2: `registers`); 10 `  data bit 3 reads 0 whatever is written`; 11 `  not tested: clock, interrupt, loopback` (from phase 3) |
| `scc-ab` | 2 | `scc_alias_ab()` | 9 SCC ×, as above; 10 `  register line A/B has no effect`; 11 `  not tested: data lines, clock, interrupt, loopback` (phase 2: `  not tested: data lines`) |
| `scc-silent` | 2 | `scc_silent(0)` | 9 `LINE(SCC UG12, no answer, ×)` |
| `scc-clock` | 3 | `scc_write(0, 0x1C, 0x18)` | 9 `LINE(SCC UG12, registers, interrupt, clock 4.28 MHz, ×)`; 10 `  clock 4.28 MHz, expected 3.67 MHz` |
| `scc-irq` | 3 | `scc_write(2, 0x0A, 0x02)` | 9 `LINE(SCC UG12, registers, interrupt, clock 3.68 MHz, ×)`; 10 `  interrupt never arrives` |
| `scc-loop` | 3 | `scc_xor(4, 0x01)` | 9 SCC × with clock 3.68 MHz; 10 `  loopback: sent $55, came back $54` |
| `scsi-stuck` | 4 | `scsi_stuck(5, 1)` | 10 `LINE(SCSI UI12, registers, bus lines, ×)`; 11 `  data bit 5 reads 1 whatever is written`; 12 `  not tested: bus lines` |
| `scsi-a0` | 4 | `scsi_alias(0)` | 10 SCSI ×; 11 `  register line A0 has no effect`; 12 `  not tested: data lines, bus lines` |
| `scsi-silent` | 4 | `scsi_silent(0)` | 10 `LINE(SCSI UI12, no answer, ×)` |
| `scsi-db3-off` | 4 | `scsi_force(0, 3, 0)` | 10 SCSI ×; 11 `  bus line DB3 (J4 pin 10): stays off when driven` |
| `scsi-short` | 4 | `scsi_short(0, 3, 0, 4)` | 10 SCSI ×; 11 `  bus lines DB3 and DB4 move together (J4 pins 10, 23)` |
| `scsi-unterminated` | 4 | `scsi_force(4, 6, 1)` | 10 `LINE(SCSI UI12, registers, bus lines driven, ✓)`; 11 `  bus line on, nothing driving it: BSY`; 12 `  plug in a drive or a terminator: if they stay on, they`; 13 `  are stuck on; then the shorts are tested too`; 40 `No fault. …` |

If a measured value (the clock) differs from the one written here by the last digit, the executor writes MAME's value in the case and says so in the notes; the rest of the line is fixed.

---

## Phase 1 — One walk for every chip

### 1.1 — `src/diag.h`, `src/walk.c`, `src/via.c`

- `struct chip` as design §4: `rd`, `wr`, `walk_reg[8]`, `walk_mask[8]`, `probe_bits`, `nset`, `nlines`, `line_check`, `line_names[4]`.
- `walk.c`: `answers`, `register_lines`, `data_lines` through `c->rd`/`c->wr` (a -1 is NO ANSWER); a register set back to 0 before the walk moves to another and at the end; the pair search within `walk_mask`; the evidence `register line <name> has no effect` and `not tested: [data lines, ]<untested>`; `found` and `more` per chip (design §4).
- `via.c`: `via_rd`, `via_wr` (probes at `base + n × stride`); the table in the new form, every `walk_reg` 6, every `walk_mask` `0xFF`, probe bits `0x28`, line names `RS0`-`RS3`.

### 1.2 — Bench

`tests/bench.lua`: the `scc_*` and `scsi_*` faults of design §9, one read tap per chip, as the VIAs'; `scc_alias_ab` and `scsi_alias` through a guarded `read_u8`.

### 1.3 — Cases

Every case: title `SE/30 DIAG 0.4` (`report.S`). Nothing else changes.

### Fence

- [ ] The VIA cases pass unchanged, through the new walk
- [ ] `make test` passes, 42 cases
- [ ] Commit: `"m4: phase 1 — one walk for every chip"`

---

## Phase 2 — The serial chip: reset, registers, its line

- `src/scc.c`: `scc_rd`, `scc_wr` (design §5.2, with the recovery wait), `scc_reset` (a control read first), the D/C `line_check` (against a plain RR12 read), the table (`walk_reg` WR12 A, far WR13 A, set {WR12 A `0x28`, WR12 B `0x88`}, lines {A/B, 12 A, 12 B}, names `A/B`, `D/C`); `extra` does nothing yet.
- `src/main.c`: `scc_reset()` first; after Main RAM, `walk(&scc_chip)` and `chip_report`. The SCC's `found` gives `registers` and its `untested` is empty in this phase: after a fault, `walk.c` writes `not tested: data lines` (register line) and nothing more.
- `Makefile`: `CSRCS` gains `src/scc.c`.
- `tests/bench.lua`: `scc_alias_ab` keeps the last pointer written (design §9).
- Cases: `clean` (phase 2), every earlier case with the SCC line, `scc-stuck`, `scc-ab` (row 11 `  not tested: data lines`), `scc-silent`.

### Fence

- [ ] `make test` passes, 44 cases
- [ ] Commit: `"m4: phase 2 — the serial chip's registers"`

---

## Phase 3 — The serial chip: clock, interrupt, loopback

- `scc.c`: `scc_extra` (design §5.2): clock against VIA1's timer 2, interrupt at level 4, loopback on channel B; the SCC's own report part (found text, its evidence lines, design §6).
- If MAME's loopback does not run with the timer as clock (design §2), record why in the notes and look in `z80scc.cpp` for the clock source it takes; the line stays as designed.
- Cases: every SCC line in its final form; `scc-stuck` and `scc-ab` gain row 11; `scc-clock`, `scc-irq`, `scc-loop`. Measure the time the SCC takes (notes).

### Fence

- [ ] `make test` passes, 47 cases
- [ ] Commit: `"m4: phase 3 — the serial chip's clock, interrupt and loopback"`

---

## Phase 4 — The SCSI chip

- `src/scsi.c`: `scsi_rd`, `scsi_wr`, the table (bits 0-1 walked in TCR, mask `0x0F`; bits 2-7 in MR, mask `0xFC`, which never sets arbitration or DMA; far ODR 0; probe bits `0x84`; set MR `0x84`, TCR `0x05`; lines A0 {2, 3}, A1 {1, 3}, A2 {2, 6}; undo MR 0 and TCR 0 in the order TCR, MR), `scsi_extra` (design §5.3: idle reads, RST, data lines, ATN/SEL/BSY/ACK, the phase lines in target mode), its report part.
- `main.c`: after the SCC, the SCSI chip. `Makefile`: `CSRCS` gains `src/scsi.c`.
- Cases: every case with the SCSI line; `scsi-stuck`, `scsi-a0`, `scsi-silent`, `scsi-db3-off`, `scsi-short`, `scsi-unterminated`. Measure the time to the summary; `SECONDS` up if needed.

### Fence

- [ ] `make test` passes, 53 cases
- [ ] Commit: `"m4: phase 4 — the SCSI chip"`

---

## Phase 5 — Docs, for the real SE/30, and the picture

- `docs/SPEC.md`:
  - **Hardware facts used**: the SCC and SCSI rows of design §2.
  - **Decisions**: the M4 decisions, dated.
  - **Open points**: add 20 (the SCC's and SCSI's real addresses), 21 (the SCSI interrupt and parity, for M7), 22 (the Z8530's recovery time, from its datasheet).
  - **For the real SE/30**: the existing row "The SCC after power on" is answered by the reset: say so.
  - **For the real SE/30**: the rows of design §9.
  - **Milestones**: M4 done.
- `docs/STYLE.md`: a chip entry's `rd`/`wr`, per-bit walk registers and masks, line names.
- `AGENTS.md`: the new faults.
- `GLOSSARY.md`: "terminated".
- Save `build/cases/clean/screen.png` as `docs/m4-scc-scsi/clean.png`; look at it.
- `make test` in a clean clone; `make run MAMEFLAGS="-str 3"`.

### Fence

- [ ] Docs changed, the picture saved and looked at
- [ ] `make test` passes, in the repo and in a clean clone
- [ ] Commit: `"m4: phase 5 — docs, for the real SE/30, and the picture"`
