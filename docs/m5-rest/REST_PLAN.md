# M5 The rest — Implementation Plan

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
| 8 | Docs, for the real SE/30, and the picture | |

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

---

The chips come in screen order, so each phase adds its line after the last one: an earlier case only gains rows. In each phase every case file gets the new line (the rules of the design's section 9, "earlier cases"), by a script in the scratchpad as for M4; the new cases are written from the design before the code.

## Phase 1 — Harness

What every later phase needs, with the report unchanged but for the title: the Apple files where the build finds them, the stand-in video ROM, the bench's new case lines, and the probe path for the FPU.

### 1.1 — Makefile, apple/, the stand-in

- `.gitignore`: `apple/`.
- `tools/vrom.py OUT`: the stand-in of design section 8; it asserts that, for every k in 0..12, some i < 256 has byte i ≠ byte i ^ (1 << k). `tools/vrom.py --crc` prints the stored CRC (for the bench).
- `Makefile`:
  - `ADBROM ?= $(wildcard apple/342s0440-b.bin)`. In `roms`, copy it. Without it, write zeros (for `make run`).
  - `VROM ?=`: the stand-in from `tools/vrom.py` unless set.
  - `test` first checks `$(ADBROM)` (so `ADBROM=` still works) and stops with `MAME runs the ADB controller's own firmware: put 342s0440-b.bin in apple/` when it is empty.
  - `roms-real`: when `apple/se30vrom.uk6` exists, `build/roms-real/macse30/` gets the image, the ADB firmware and that file; `test` depends on it.
  - Update the comment of `roms`: zeros no longer.

### 1.2 — Bench

`tools/bench.py`:
- `SECONDS = 4`.
- Environment `TZ=UTC`, and `-rtc 20261121140500` unless the case has `rtc: …`.
- `mame: OPTIONS` (parsed with `shlex.split`, appended to the command).
- `vrom: real`: `-rompath build/roms-real`; with no `apple/se30vrom.uk6`, the case is skipped and listed as skipped (not failed).
- `{VCRC}` and `{VCRC_RD}` (the stand-in's CRC with the case's `vrom_flip(off, bit)` faults applied, computed with the algorithm of design 5.7).
- Docstring updated.

### 1.3 — The probe, pin_evidence, title

- `src/start.S`, `exception`: first, when `probe_active` is set and SP is inside `STACK_LOW`..`STACK_TOP` (as `buserr` checks), `bra probe_fault` (an exception during a probe returns −1 from it). Comment why: the FPU's F-line, and the SP check for steps 1-3.
- `src/text.c`: `pin_evidence(pos, pin, signal, what)` → `POS pin N (SIGNAL): WHAT` (design 4); prototype in `diag.h`.
- `src/via.c`: `via1_usable(const struct result *)`, `via2_usable(const struct result *)` (design 4), declared in `diag.h`; `scc.c` uses `via1_usable` in place of its own.
- `src/report.S`: title `SE/30 DIAG 0.5`.

### 1.4 — MAME cases

Every case: title `SE/30 DIAG 0.5`, nothing else. If the real ADB firmware, now running in every case, moves any earlier line (a VIA1 count, a flag), find why before changing a case, and write it in the notes.

### Fence

- [ ] `tools/vrom.py` writes the stand-in; `make test` stops with the message when `apple/342s0440-b.bin` is moved away, and runs when it is back
- [ ] `make test` passes, 53 cases
- [ ] Commit: `"m5: phase 1 — harness: apple/, the stand-in video ROM, bench options"`

---

## Phase 2 — The sound chip

### 2.1 — `src/sound.c`

`sound_test` and `sound_report`, design 5.2 and the sound table of section 6. Pin tables `ue10_data[8] = {22, 21, 20, 19, 18, 17, 16, 15}`, `ue10_addr[12] = {41, 42, 43, 44, 1, 2, 3, 4, 7, 8, 9, 10}`; signal names `D24`-`D31`, `A0`-`A11`. The pair search as `walk.c`'s. The sample rate shown to 100 Hz (`22.3`). The tone with `tone` set. `struct sound_result` and the prototypes in `diag.h`; `CSRCS` gains `src/sound.c`.

### 2.2 — `src/main.c`

After SCSI: `sound_test(&r1, &r2, 1, &snd); faults += sound_report(&snd);`.

### 2.3 — Bench faults

`tests/bench.lua`: `asc_stuck`, `asc_silent`, `asc_alias`, `asc_stopped`, `via_hide` (design section 9). `via_hide` and the later `via_force`/`via_xor` filter on the register (offset bits 9-12), unlike `via_stuck`.

### 2.4 — MAME cases

New, from the design's case table: `sound-d29`, `sound-a5`, `sound-silent`, `sound-irq`, `sound-stopped`. Every other case: the sound line and the tone line (or, where VIA1 or VIA2 cannot be used, the lines of section 9's last row).

### Fence

- [ ] `make test` passes, 58 cases
- [ ] Commit: `"m5: phase 2 — the sound chip"`

---

## Phase 3 — The SWIM and the drives

### 3.1 — `src/swim.c`

`swim_chip` (design 5.3), `swim_test`, `swim_report`. The IWM line checks with the majority over bits 0-5; the mode-register data check; the newer mode, `walk(&swim_chip, &r->walk)`; back to IWM; the drives with VIA1 PA5. Register 7 appears nowhere in the file: a comment says why. `CSRCS` gains it; main calls it after the sound chip.

### 3.2 — Bench

`swim_stuck`, `swim_silent`, `swim_alias(line)`: the alias needs read and write taps over a model of the IWM switches (Q6, Q7, mode, enable), as the prototype (`scratchpad/swim-proto/proto.lua`, session of 2026-11-21) did; copy what it needs into `bench.lua` with its comment.

### 3.3 — MAME cases

New: `swim-stuck`, `swim-silent`, `swim-a2`, `swim-no-j6` (`mame: -fdc:1 ""`). Every other case: the SWIM line.

### Fence

- [ ] `make test` passes, 62 cases
- [ ] Commit: `"m5: phase 3 — the SWIM and the drives"`

---

## Phase 4 — The clock chip

### 4.1 — `src/rtc.c`

`rtc_test`, `rtc_report`, design 5.4: the bit-bang with three ORB writes per bit, write protection first and last, the seconds twice, the wait of at most 1.2 s by VIA1 T2, the date. Main calls it after the SWIM.

### 4.2 — Bench

`via_force(v, reg, bit, x)`.

### 4.3 — MAME cases

New: `rtc-data`, `rtc-1hz`, `rtc-battery` (`rtc: 20400206062816`). Every other case: the clock line (`not tested: needs VIA1` where VIA1 cannot be used). Measure the emulated time to the summary (the tone runs before the clock chip) and set `SECONDS` to twice it, rounded up; write both in the notes.

### Fence

- [ ] `make test` passes, 65 cases
- [ ] Commit: `"m5: phase 4 — the clock chip"`

---

## Phase 5 — ADB

### 5.1 — `src/adb.c`

`adb_test`, `adb_report`, design 5.5: init, `talk` with the held-reply resend, the three Talks, the address nibble check. Main calls it after the clock chip.

### 5.2 — Bench

`via_xor(v, reg, x)`, `adb_absent(addr)`.

### 5.3 — MAME cases

New: `adb-dead`, `adb-no-keyboard`, `adb-garbled`, `adb-int-on`. Every other case: the ADB line.

### Fence

- [ ] `make test` passes, 69 cases
- [ ] Commit: `"m5: phase 5 — ADB"`

---

## Phase 6 — The FPU

### 6.1 — `src/fpu.S`

`fpu_test(struct fpu_result *)`, design 5.6, under `probe_sp`/`probe_active` for the whole test, so any exception returns −1. It pushes nothing and uses only `%d0 %d1 %a0 %a1` and the result struct (design 5.6, "Registers"). The opposite value goes through FPSR between each FPIAR write and its read. Makefile: `SRCS` gains it; its rule adds `-Wa,-m68882`.

### 6.2 — `src/fpu.c`

`fpu_report` (C, no FPU instruction), with the pin table `ui5_data[32]` of design section 2. `CSRCS` gains it; main calls both after ADB.

### 6.3 — MAME cases

None new (design section 9, "not injected"). Every other case: the FPU line.

### Fence

- [ ] `make test` passes, 69 cases
- [ ] Commit: `"m5: phase 6 — the FPU"`

---

## Phase 7 — The video ROM

### 7.1 — `src/vrom.c`

`vrom_test`, `vrom_report`, design 5.7. Pin tables `uk6_data[8] = {11, 12, 13, 15, 16, 17, 18, 19}`, `uk6_addr[13] = {10, 9, 8, 7, 6, 5, 4, 3, 25, 24, 21, 23, 2}`. Main calls it after the FPU.

### 7.2 — Bench

`vrom_stuck`, `vrom_silent`, `vrom_alias`, `vrom_flip`.

### 7.3 — MAME cases

New: `vrom-d29`, `vrom-a3`, `vrom-cell`, `vrom-silent`, `vrom-real`. Every other case: the video ROM line with `{VCRC}`.

### Fence

- [ ] `make test` passes, 74 cases (73 without `apple/se30vrom.uk6`, one skipped)
- [ ] Commit: `"m5: phase 7 — the video ROM"`

---

## Phase 8 — Docs, for the real SE/30, and the picture

- `docs/SPEC.md`:
  - a dated M5 block of decisions (REST.md's);
  - rule 4: "the clock chip's time and settings are left alone";
  - the hardware facts: rows for the sound chip, SWIM and drives, clock chip, ADB, FPU, video ROM (design section 2); correct "Limits of MAME" (ADB: the controller runs its own firmware, the keyboard and mouse are high level) and the toolchain's paragraph on the Apple files (`apple/`);
  - open points 7 (the test reads the top 8K, which is the same place either way), 8 (answered: MAME emulates it, as a 68881), 9 (answered for the ASC and SWIM), and new ones for the unverified facts that are not runs;
  - the rows of design section 9 in "For the real SE/30";
  - the example report of "The report", which still shows M5's lines as first imagined (`FPU UI5 68882`, `seconds advance`, `controller answers`): the lines of design section 6;
  - M5 marked done with the date.
- `docs/STYLE.md`: `pin_evidence`, `fpu.S`'s assembler flag and its registers, the exception path of the probes, `via1_usable`/`via2_usable`, the wait rule (T2 differences mod 2^16, plus a read cap), the bench's case lines `mame:`, `rtc:`, `vrom:`.
- `AGENTS.md`: the new faults, `apple/`, the test time.
- `GLOSSARY.md`: any word the screen now uses that needs one (a candidate: "Drive", for the floppy drive on J8 or J6).
- `docs/m5-rest/clean.png` saved, looked at, and shown to Fred.

### Fence

- [ ] SPEC.md has the rows, the picture is saved
- [ ] `make test` passes in the repo and in a clean clone (with `apple/` copied in)
- [ ] Commit: `"m5: phase 8 — docs, for the real SE/30, and the picture"`
