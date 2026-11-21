# M3 Main RAM — Implementation Plan

Design: [RAM_DESIGN.md](RAM_DESIGN.md)
Spec: [RAM.md](RAM.md)

| Phase | Description | Status |
|-------|-------------|--------|
| 1 | Bench: RAM size per case, taps across map changes, RAM faults; the frame's last-row rule | Done 2026-11-21 |
| 2 | Overlay off, the banks found and sized, the Main RAM line | Done 2026-11-21 |
| 3 | Data lines per SIMM | Done 2026-11-21 |
| 4 | Address lines per bank | Done 2026-11-21 |
| 5 | Docs, for the real SE/30, and the picture | |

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

---

## The expected screens

Cases as in M1 and M2. Every case: row 1 `SE/30 DIAG 0.3`. Every case reaching the VIAs has M2's rows 6 and 7 (or its VIA rows), then the Main RAM line on the next row. `RAM_OK(x)` is `Main RAM          ` + x, spaces, `OK` ending at column 59; `RAM_FAIL(x)` with `FAIL`; `RAM_SKIP(x)` with `SKIPPED`.

**`clean`**: rows 1, 3-7 as M2's `clean` (counts 8011); row 8 `RAM_OK(A: 4 x 1M   B: 4 x 1M)`; row 40 `No fault. Nothing more is tested in this version.`

**The earlier cases** (phase 2 on):

| Case | Rows that change, besides the title |
|---|---|
| `rom-bit`, `via1-timers-differ`, `via2-rate`, `via-clocks-differ`, `via1-irq-never`, `via2-irq-stuck`, `via2-timer-stopped` | the Main RAM line of `clean` on the row after the last VIA row |
| `via1-stuck-0`, `via1-invert`, `via1-rs0` | `RAM_SKIP(needs VIA1)` on the row after the VIA2 line |
| `via2-stuck-1`, `via2-short`, `via2-rs3`, `via2-silent` | `RAM_SKIP(needs VIA2)` on the row after VIA2's last row |
| `many` | `RAM_SKIP(needs VIA1 and VIA2)` on row 10 |
| the video RAM cases, `exception` | none |

**The M3 cases**:

| Case | `ram:` | Faults | Rows from 8 |
|---|---|---|---|
| `ram-1m` | 1M | | 8 `RAM_OK(A: 4 x 256K   B: empty)` |
| `ram-2m` | 2M | | 8 `RAM_OK(A: 4 x 256K   B: 4 x 256K)` |
| `ram-4m` | 4M | | 8 `RAM_OK(A: 4 x 1M   B: empty)` |
| `ram-5m` | 5M | | 8 `RAM_OK(A: 4 x 1M   B: 4 x 256K)` |
| `ram-16m` | 16M | | 8 `RAM_OK(A: 4 x 4M   B: empty)` |
| `ram-128m` | 128M | | 8 `RAM_OK(A: 4 x 16M   B: 4 x 16M)` |
| `bank-a-dead` | | `ram_dead(0, 0x3FFFFF, n, 0)`, n = 0 to 3 | 8 `RAM_FAIL(A: none)`; 9 `  Bank A: no SIMM answers`; 10 `  not tested: bank B`; 40 `1 fault.` |
| `simm3a-bit5` | | `ram_stuck(0, 0x3FFFFF, 5, 0)` | 8 `RAM_FAIL(A: 4 x 1M   B: 4 x 1M)`; 9 `  SIMM3A: data bit 5 reads 0 whatever is written`; 40 `1 fault.` |
| `simm3a-mixed` | | `ram_stuck(0, 0x3FFFFF, 1, 0)`, `ram_stuck(0, 0x3FFFFF, 5, 0)`, `ram_stuck(0, 0x3FFFFF, 7, 1)` | 8 FAIL; 9 `  SIMM3A: data bits 1, 5, 7 fail` |
| `simm2b-dead` | | `ram_dead(0x400000, 0x7FFFFF, 3, 0xFF)` | 8 FAIL; 9 `  SIMM2B: missing or dead` |
| `simm-short` | | `ram_follow(0, 0x3FFFFF, 14, 2)` | 8 FAIL; 9 `  SIMM3A data bit 2 and SIMM3B data bit 6 move together` |
| `bank-a-line9` | | `ram_alias(0, 0x3FFFFF, 9)` | 8 FAIL; 9 `  Bank A: address line 9 has no effect` |
| `bank-b-line12` | | `ram_alias(0x400000, 0x7FFFFF, 12)` | 8 FAIL; 9 `  Bank B: address line 12 has no effect` |
| `bank-a-many-lines` | | `ram_alias(0, 0x3FFFFF, k)`, k = 3 to 8 | 8 FAIL; 9-12 `  Bank A: address line k has no effect`, k = 3 to 6; 13 `  Bank A: and 2 more address lines fail` |

Every FAIL case: row 40 `1 fault. Nothing more is tested in this version.`

---

## Phase 1 — Bench, and the frame's last row

### 1.1 — `tools/bench.py`

- `parse` accepts a line `ram: SIZE` before `---` (at most one).
- MAME gets `-ramsize SIZE`, `8M` when absent.

### 1.2 — `tests/bench.lua`

- The taps below `$4000 0000` are kept in `bench.low_taps` too. `bench.start` subscribes once with `space:add_change_notifier(function(what) … end)` and keeps the subscription. The callback sets `bench.overlay_off` on the first `"rw"`, then calls `reinstall()` on each of `bench.low_taps`.
- The RAM taps pass the data unchanged until `bench.overlay_off` is set: before it, they would change the reset vectors read through the overlay.
- `ram_stuck`, `ram_follow`, `ram_dead`, `ram_alias` (design §9): one read tap per range, the changes applied in order, as video RAM's. `ram_alias` reads through `space:read_u32` with a guard.

### 1.3 — `src/text.c`, `src/report.S`

- `take_row`: past `ROW_LAST`, return -1 and, once, write `  and more not shown` on `ROW_LAST`; `report_line` and `evidence` draw nothing on -1.
- Title `SE/30 DIAG 0.3`.

### 1.4 — Cases

Every case: title 0.3. Nothing else changes (8 MB makes no difference before step 5).

### Fence

- [ ] `make test` passes, 28 cases, MAME at 8 MB
- [ ] Commit: `"m3: phase 1 — bench: RAM size, taps across map changes, RAM faults"`

---

## Phase 2 — Overlay off, the banks, the Main RAM line

### 2.1 — `src/crt.S`, `src/diag.h`

`probe_read32`, `probe_write32` as the byte probes; the `ram.c` interface of design §4.

### 2.2 — `src/ram.c`

- `ram_test`: design §5.1 (needs, overlay off, VIA2's DDRA), §5.2 `bank_data` (results kept, not yet reported), §5.3 sizing of A and B with the mirror check. Every access through the probes, the instruction cache on for the whole step (`crt.S`: `void icache(int on)`).
- `ram_report`: the Main RAM line (design §6: sizes, `A: none`, `needs …` SKIPPED), and for bank A absent its two lines. FAIL only for bank A absent in this phase.
- `Makefile`: `CSRCS` gains `src/ram.c`. `main.c`: `ram_test` and `ram_report` after the VIA lines.

### 2.3 — Cases

`clean`, every earlier case as "The earlier cases", `ram-1m`, `ram-2m`, `ram-4m`, `ram-5m`, `ram-16m`, `ram-128m`, `bank-a-dead`. Record each size's chosen codes in the notes, and the emulated time of `ram_test` at 8 MB and 128 MB.

### Fence

- [ ] `src/ram.c` with `ram_test`, `ram_report`; the long probes
- [ ] `make test` passes, 28 + 7 cases
- [ ] Commit: `"m3: phase 2 — overlay off, the banks found and sized"`

---

## Phase 3 — Data lines per SIMM

- `ram_report`: the pair line, then per SIMM `missing or dead`, one kind of bit, or `fail`, with the pair's bits left out (design §6). Either bank's data fault is FAIL.
- Cases: `simm3a-bit5`, `simm3a-mixed`, `simm2b-dead`, `simm-short`.

### Fence

- [ ] `make test` passes, with the 4 new cases
- [ ] Commit: `"m3: phase 3 — data lines per SIMM"`

---

## Phase 4 — Address lines per bank

- `ram.c`: `bank_lines` (design §5.4, through the probes) for each present bank; `ram_report`: up to 5 lines per bank, else 4 and `and K more`.
- Cases: `bank-a-line9`, `bank-b-line12`, `bank-a-many-lines`.

### Fence

- [ ] `make test` passes, with every case of "The expected screens"
- [ ] Commit: `"m3: phase 4 — address lines per bank"`

---

## Phase 5 — Docs, for the real SE/30, and the picture

- `docs/SPEC.md`:
  - **Hardware facts used**: the rows of design §2.
  - **Decisions**: the M3 decisions of RAM.md, dated.
  - **Open points**: 5 answered for main RAM (the sockets' data lines, from the schematic; which socket of a pair is A stays open); 6 answered in part (bank B's place is found by probing); 11's other half answered (the cap and `and more not shown`); add 18 (where bank B starts on the real glue) and 19 (what space past the RAM gives).
  - **For the real SE/30**: the rows of design §9.
  - **Milestones**: M3 done.
- `docs/STYLE.md`: the case's `ram:` line; taps put back across map changes.
- `AGENTS.md`: the `ram_*` faults and `ram:`.
- Save `build/cases/clean/screen.png` as `docs/m3-ram/clean.png`; look at it.
- `make test` in a clean clone; `make run MAMEFLAGS="-str 3"`.

### Fence

- [ ] The docs are changed, `docs/m3-ram/clean.png` exists and was looked at
- [ ] `make test` passes, in the repo and in a clean clone
- [ ] Commit: `"m3: phase 5 — docs, for the real SE/30, and the picture"`
