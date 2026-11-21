# M3 Main RAM — Spec

The third milestone of [SPEC.md](../SPEC.md): step 5 of the ladder. The overlay switches off, then each bank of main RAM is found, sized, and its data and address lines tested, down to the SIMM.

## What it adds

- **The overlay off**: VIA1 PA4 driven low, so RAM appears at 0. The ROM keeps running at its own address, and its vectors stay the image's (VBR, M2).
- **The banks**: bank A, then bank B, found and sized. VIA2 PA6-7 tell the glue the size of bank A's chips.
- **The data lines of each bank**, reported per SIMM socket.
- **The address lines of each bank**, by the CPU's address line.
- **The Main RAM line**: the size of each bank's SIMMs, and its evidence lines.
- **A rule for a report longer than the frame** (deferred from M1).
- **The bench** runs MAME with a RAM size per case, 8 MB by default.
- **The title** is `SE/30 DIAG 0.3`.

M3 does not test the cells of main RAM: the long RAM test comes with the passes (M6, SPEC.md rule 5).

## Decisions

Decided by Fred on 2026-11-21:

- **Size, data lines and address lines only**: the per-bank, per-SIMM verdict within seconds. The cells come in M6.
- **A report that could pass the frame is capped**: per bank, one line per SIMM that gathers its bad bits, at most 4 address-line lines then `and K more`. If anything still would not fit, the last row of tests (row 38) says `and more not shown`.
- **Inside a SIMM, data bits are the SIMM's own** (`data bit 5` is its DQ5), as for the VIAs in M2. **Address lines are the CPU's** (`address line 21`): the trace to follow from the glue.
- **Main RAM runs only when both VIAs' register and data lines passed**: VIA1 switches the overlay, VIA2 sets bank A's size. Otherwise the line reads `needs VIA1` (or VIA2, or both) and `SKIPPED`.
- **On the screen, a bank is named by its labels** (decided after the implementation, 2026-11-21): `SIMM3+4` and `SIMM1+2`, not bank A and B, which nothing on the board says; SIMM sizes as sold (`1MB`). Every line is read as by someone with the board in front of them (AGENTS.md, "The user first").
- **The sockets are named as on the schematic**: `SIMM3A`, `SIMM3B`, `SIMM4A`, `SIMM4B` in bank A, `SIMM1A` … `SIMM2B` in bank B. The board prints `SIMM1` to `SIMM4`, one label per pair of sockets (Fred's board, photo of 2026-11-21). Which socket of a pair is A is settled in M7 by a run with one SIMM pulled.
- **The cases run MAME with 8 MB** (eight 1 MB SIMMs) unless they say otherwise, plus one case per other size: 1, 2, 4, 5, 16 and 128 MB. Fred can test 128 MB on a real SE/30.
- **M7 can run on more than one SE/30**: Fred has several, with different RAM.

## The screens

With no fault, 8 MB:

```
╔══════════════════════════════════════════════════════════════╗
║ SE/30 DIAG 0.3                                               ║
╟──────────────────────────────────────────────────────────────╢
║ CPU and ROM       code is running                         OK ║
║ ROM checksum      3A7F19C2                                OK ║
║ Video RAM         64K                                     OK ║
║ VIA1              registers, interrupt, clock 783 kHz     OK ║
║ VIA2              registers, interrupt, clock 783 kHz     OK ║
║ Main RAM          SIMM3+4: 4 x 1MB   SIMM1+2: 4 x 1MB     OK ║
║                                                              ║
  ...
║ No fault. Nothing more is tested in this version.            ║
╚══════════════════════════════════════════════════════════════╝
```

A RAM fault, for example:

```
║ Main RAM          SIMM3+4: 4 x 1MB   SIMM1+2: 4 x 1MB   FAIL ║
║   SIMM3A: data bit 5 reads 0 whatever is written             ║
║   SIMM1+2: address line 12 has no effect                     ║
```

The design gives every line.

## What the tests show

| Case | Fault | Shows |
|---|---|---|
| each RAM size | none, MAME at 1, 2, 4, 5, 8, 16, 128 MB | the sizes found, bank B empty where it is |
| a SIMM's data bit | stuck, or several bits of one SIMM | the SIMM's line |
| a dead SIMM | one SIMM's byte reads a constant | `missing or dead` |
| two data bits shorted | across two SIMMs | the pair line |
| bank A dead | every byte of bank A constant | `no SIMM answers` |
| an address line | in bank A, in bank B, many in bank A | its line, the cap |
| a VIA failed | a VIA data line (M2's case) | `needs VIA`, SKIPPED |

Faults are read taps on RAM addresses, on one byte lane for a SIMM. MAME has no SIMMs: a lane of a bank stands for its SIMM.

For the real SE/30, M3 adds rows to the list of SPEC.md: where bank B really starts, which socket of a pair is A, what an empty bank B reads, and the 128 MB configuration.

## Done when

- `make test` passes, with every case of the design.
- The clean case reads as above, and MAME's picture of it is saved here and has been looked at.
- SPEC.md's hardware facts, open points and "For the real SE/30" carry what M3 learned.
