# M5 The rest — Implementation Plan

Done on 2026-11-21, commits `5a42ab6` (phase 1) to the phase 8 commit; docs reviewed in `c999b2f`. The phases and their tasks are in git history (commit `c999b2f`); the code and `tests/cases/` are the truth.

Design: [REST_DESIGN.md](REST_DESIGN.md)
Spec: [REST.md](REST.md)

| Phase | Description | Status |
|-------|-------------|--------|
| 1 | Harness: apple/, the stand-in video ROM, bench options, a probe that survives any exception, pin_evidence, title 0.5 | Done 2026-11-21 |
| 2 | The sound chip: memory, registers, interrupt, sample rate, tone | Done 2026-11-21 |
| 3 | The SWIM and the drives | Done 2026-11-21 |
| 4 | The clock chip | Done 2026-11-21 |
| 5 | ADB | Done 2026-11-21 |
| 6 | The FPU | Done 2026-11-21 |
| 7 | The video ROM | Done 2026-11-21 |
| 8 | Docs, for the real SE/30, and the picture | Done 2026-11-21 |

Build gate: `make`
Test gate:  `make test`

## Implementation notes

**Phase 1** (2026-11-21):

- The real ADB firmware, now in every case, moved no earlier line: the 53 cases pass with only the title changed.
- The stand-in's checksum is `FD658565`; `tools/vrom.py --check apple/se30vrom.uk6` gives `4F71FF1A 4F71FF1A` (computed, stored).
- `make test` takes about 17 s (`SECONDS = 4`, was 10 s at 2).
- Without the firmware, `make test` stops with the design's message; `make roms` and `make run` still work with zeros.

**Phase 2** (2026-11-21):

- The five sound cases passed at their first execution.
- **The sample rate is shown to 100 Hz** (`22.3 kHz`), not 10 Hz: the first full run gave `22.25` in two cases and `22.26` in the others. MAME's 22 257 Hz is 2 Hz from the 22.255 boundary, and the count between two half-empty points moves by a few VIA counts with the polling (VIA2's flag is not read when VIA2 cannot be used). At 100 Hz the boundaries (22.25, 22.35) are 13 counts away. The design is updated.
- `pin_evidence` takes its separator from the caller (`": reads 0 …"`, `" has no effect"`): the address lines have no colon.
- 58 cases pass.

**Phase 3** (2026-11-21):

- The four SWIM cases passed at their first execution; the two drives read as there in every other case.
- **The read of register 8 after a line failure follows the prototype**: only after L0 (the case where A2 stuck low enabled a drive), not after every failure as the design first said. The design is updated.
- `swim_alias` is the prototype's model, the line stuck high; `swim_chip` has no `extra` (main calls `swim_test`, then `chip_report`).
- 62 cases pass.

**Phase 4** (2026-11-21):

- The three clock cases passed at their first execution.
- **Time**: the clean report ends at about 2.05 s of emulated time; the worst case (`rtc-1hz`, the full 1.2 s wait) at about 2.7 s. `SECONDS = 6`. `make test` takes about 19 s.
- `struct rtc_result` gains `odd` (a read neither 0 nor all ones), which tells `no answer` from `the clock does not run`.
- 65 cases pass.

**Phase 5** (2026-11-21):

- The four ADB cases passed at their first execution; with the real firmware, the keyboard and the mouse answer in every other case.
- A Talk whose command byte is not clocked out after the first (the keyboard's) counts as a reply cut short (garbled), not as `no answer`: the controller answered once already.
- 69 cases pass.

**Phase 6** (2026-11-21):

- **The opposite value goes through FPSR, not FP7**: the first run failed the FPU line in a few cases, with pins reading wrong. An FMOVE to an FP register is an arithmetic instruction, and every one loads FPIAR with its own address (`m68kfpu.cpp:1488`; the real 68882 does the same: it is what FPIAR is for). A move to FPSR, a control register, puts the 32 bits on the bus and leaves FPIAR alone; FPSR is cleared before the computation. The design is updated.
- `fpu.o` alone is assembled with `-Wa,-m68882` (a target-specific `ASFLAGS`).
- 69 cases pass; MAME's FPU passes in every one.

**Phase 7** (2026-11-21):

- The six video ROM cases passed at their first execution once the expected rows were padded right: `{VCRC}` and `{VCRC_RD}` are not 8 characters wide as `{STORED}` is, so the case script pads them as their 8 hex digits.
- `vrom-real` runs Fred's video ROM: `checksum 4F71FF1A ✓`.
- 74 cases pass.

**Phase 8** (2026-11-21):

- `docs/SPEC.md`: the M5 decisions; rule 4 (the clock's time and settings); the example report's M5 lines; hardware facts for the sound chip, SWIM, clock chip, ADB, FPU, video ROM, and the position UK6; the Apple files and MAME's limits (ADB runs its firmware, the FPU answers as a 68881); open points 7 to 9 answered or narrowed, 23 to 27 new; eleven rows in "For the real SE/30" in place of the three M5 placeholders; M5 marked done.
- `docs/STYLE.md`: the waits on VIA1's timer, `via1_usable`/`via2_usable`, `pin_evidence`, exceptions during a probe, `fpu.S`, the case lines `rtc:`, `mame:`, `vrom:`. `AGENTS.md`: `apple/`, the faults, about 20 s. `GLOSSARY.md`: Drive, Tone.
- `docs/m5-rest/clean.png` saved and looked at.
- `make test` passes in the repo and in a clean clone with `apple/` copied in (74 of 74). `make run MAMEFLAGS="-str 3"` exits by itself.
