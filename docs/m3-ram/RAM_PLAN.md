# M3 Main RAM — Implementation Plan

Done on 2026-11-21, commits `bea91f8` (phase 1) to the phase 5 commit. The phases and the expected screens are in git history (commit `4eac2fe`); the code and `tests/cases/` are the truth.

Design: [RAM_DESIGN.md](RAM_DESIGN.md)
Spec: [RAM.md](RAM.md)

| Phase | Description | Status |
|-------|-------------|--------|
| 1 | Bench: RAM size per case, taps across map changes, RAM faults; the frame's last-row rule | Done 2026-11-21 |
| 2 | Overlay off, the banks found and sized, the Main RAM line | Done 2026-11-21 |
| 3 | Data lines per SIMM | Done 2026-11-21 |
| 4 | Address lines per bank | Done 2026-11-21 |
| 5 | Docs, for the real SE/30, and the picture | Done 2026-11-21 |

Build gate: `make`
Test gate:  `make test`

## Implementation notes

**Phase 1** (2026-11-21):

- `tap()` in `bench.lua` reads the tap's own `addrstart` (`ref-mem.rst:208`) to decide whether it goes in `bench.low_taps`, instead of each call passing its start.
- The 28 earlier cases pass with MAME at 8 MB and title 0.3. The RAM faults and the reinstall path are first exercised in phases 2 and 3.

**Phase 2** (2026-11-21):

- `ram.c` was written whole first and run against every M3 case: all 42 passed at their first execution. It was then cut back to this phase (no `bank_lines`, no SIMM or address evidence, FAIL only for bank A absent), and the 7 later cases set aside, so that the phase stands on its own: 35 cases pass.
- Codes chosen, as the design's table: 1M and 2M code 0; 4M, 5M and 8M code 1; 16M code 2; 128M code 3. The Main RAM lines of the 7 sizes came out as expected.
- **Time**: step 5 takes about 6 ms of emulated time at 8 MB and at 128 MB alike (the report ends at 0.9145 s and 0.9148 s). `SECONDS` stays 2.
- `bank-a-dead` passes: the RAM taps act only after the overlay goes off, and are put back after each change of the map.
- `icache(int on)` in `crt.S`; `ram_test` wraps the step in it.

**Phase 3** (2026-11-21):

- The SIMM evidence of design §6, one line per socket, the pair's bits left out. 39 cases pass, the 4 new ones included.
- `bank_evidence` already holds the address lines' part, which prints nothing until phase 4 fills `lines_bad`.

**Phase 4** (2026-11-21):

- `bank_lines` through the probes, for each present bank. All 42 cases pass.
- **A path no case covers**: exactly 5 bad lines. A one-off case (lines 3 to 7 of bank A) drew all five lines and no `and K more`, as the design says. Not kept: `bank-a-many-lines` covers the cap.

**Phase 5** (2026-11-21):

- `docs/SPEC.md`:
  - a dated M3 block of decisions;
  - the RAM rows of the hardware facts;
  - open points 5, 6 and 11 answered as far as M3 can, 18 and 19 added;
  - five rows in "For the real SE/30";
  - M3 marked done.
- `docs/STYLE.md` and `AGENTS.md`: the `ram:` line, the `ram_*` faults, the taps across map changes.
- `docs/m3-ram/clean.png` saved and looked at: the Main RAM line `A: 4 x 1M   B: 4 x 1M  OK` under the VIAs.
- `make test` passes in the repo and in a clean clone (42 of 42). `make run MAMEFLAGS="-str 3"` exits by itself; it runs MAME's default 2 MB unless `MAMEFLAGS` gives `-ramsize`.
