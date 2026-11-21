# M6 Passes — Spec

The sixth milestone of [SPEC.md](../SPEC.md). The tests no longer stop after one round: they repeat until power off, so that a fault that comes and goes (a cracked trace that opens when the board warms up or flexes) is caught. Between two passes, the long RAM test checks the cells of main RAM, 4 MB at a time.

## What it adds

- **Passes.** After the first pass, steps 4 to 6 start again, and keep repeating until power off. The title row counts them: `PASS 5`.
- **What stays on the screen.**
  - Once a test has failed, its line keeps its × and its evidence lines, even when a later pass finds nothing.
  - The evidence of every pass is merged: a pin seen failing in pass 3 stays listed when pass 9 sees another.
  - When the test also passed in some pass, a line under it says how often it failed.
  - Until a test first fails, its line shows what the latest pass found, so the clock's time moves on.
- **Video RAM's lines in every pass from the second on.** Its data and address lines are checked again, without wiping the screen: each byte tested is put back at once. Its cells stay tested at power on only.
- **The cell test** (the long RAM test, SPEC.md rule 5):
  - Every cell of main RAM is written and read back with a march test, going up the addresses and back down. It finds cells stuck at 0 or 1, cells that change when their neighbour is written, and addresses that reach the wrong cell.
  - It runs twice: once with all zeros and ones, once with alternating bits, which also finds two bits of one chip disturbing each other.
  - After each pass, 4 MB are tested, in four parts of 1 MB that alternate between SIMM3A-SIMM4B and SIMM1A-SIMM2B. All eight SIMMs are then tested within the first 2 MB.
  - When all of main RAM has been tested, the cell test starts again: its own RAM pass number goes up.
- **A RAM zone at the bottom of the screen**, one line behind its own divider above the summary. It shows the RAM pass, the four SIMMs under test (or `paused` while the chips are tested), the MB done out of the total, to 0.1 MB, and a bar. The MB count moves about every half second.
- **A bad cell is reported under Main RAM**, which turns ×, as soon as its part of the test ends: the SIMM, the data bit and how many wrong reads.
- **First pass only:**
  - the tone;
  - the clock chip's one write (write protection);
  - the SCSI bus reset;
  - asking the floppy drives whether they are there.

  They act outside the board, and repeating them every few seconds for hours would not be harmless. Each one runs the first time its test gets to it, so a chip that fails in pass 1 and passes later still gets it once. Later passes test the chips themselves: every SCSI bus line but the reset, the SWIM's registers. Their lines keep what that first time found.
- The summary row says `The tests repeat until power off.` The title is `SE/30 DIAG 0.6`.

## Decisions

Decided by Fred on 2026-11-21:

- **A pass, then 4 MB of cells.** A pass of chip tests (about 2 s in MAME), then 4 MB of the cell test (about 23 s in MAME, measured; the board's RAM is slower), and again. Every chip is then tested every 25 s or so, whatever the RAM size. At 16 MB, the slice after chip pass 4 ends the first RAM pass, and the second RAM pass starts in the slice after chip pass 5, while the title reads `PASS 5`.
- **The cell test starts after the first pass** (rule 5: quick checks first).
- **Both patterns of the march**: all zeros and ones, then alternating bits.
- **1 MB parts alternating between the two groups of SIMMs.** Every read and write reaches the four SIMMs of a bank at once (each holds 8 of the 32 bits: SPEC.md, the sockets), so a SIMM cannot be tested on its own. Alternating the two banks tests all eight SIMMs within the first 2 MB of the first RAM pass.
- **The RAM zone** at the bottom, as in the mock-up below. No addresses: an address says nothing at the board; the SIMMs and the MB count do.
- **A fault that came and went** keeps its ×, with the evidence of every pass merged, and a line with how often it failed. A steady fault gets no such line. A line that says something was not tested stays only while every failing pass said so.
- **Video RAM's data and address lines are checked again in every pass** (SPEC.md open point 12), with each byte put back. Its cells stay at power on only. This changes the decision of 2026-11-20, "Video RAM is tested once, at power on", for its lines.
- **First pass only**: the tone (as decided in M5), the clock's write, the SCSI bus reset, the floppy drives.

```
║ Video ROM UK6     checksum FD658565                        ✓ ║
║                                                              ║
╟──────────────────────────────────────────────────────────────╢
║ RAM cells, pass 1: SIMM1A 1B 2A 2B  5.3 of 16 MB  ███░░░░░░░ ║
╟──────────────────────────────────────────────────────────────╢
║ No fault. The tests repeat until power off.                  ║
╚══════════════════════════════════════════════════════════════╝
```

## What the tests show

Every case of M1 to M5 still gives its report, now at the end of the first pass, with `PASS 1`, the RAM zone and the new summary.

| Case | Fault | Shows |
|---|---|---|
| clean | none, one pass | the report of M5, `PASS 1`, `RAM cells: start after the first pass` |
| clean, three passes | none | `PASS 3`, every line ✓, the RAM zone after its first RAM pass (8 MB in two slices) |
| a chip fault in one pass only | a VIA data bit stuck in pass 2 only, seen at the end of pass 3 | the VIA line ×, its evidence, `came and went: failed in 1 of 3 passes, last in pass 2` |
| a steady fault | the same fault in every pass | its evidence, no "came and went" line |
| two faults in two passes | different bits of one chip in passes 2 and 3 | both bits listed |
| video RAM in one pass only | a video RAM data pin stuck, or an address line with no effect, in pass 2 only | the Video RAM line ×, the pin or line, the "came and went" line |
| a bad cell | one bit of one long of SIMM4A wrong in the cell test | Main RAM ×, `SIMM4A: data bit 5 wrong 10 times in the cell test` |
| the other bank | a bad cell in SIMM1B | found in the first slice, under Main RAM |
| first pass only | two passes, the SCSI reset line made to read wrong in pass 2 | SCSI ✓ (the reset is not driven again), the tone line still there |

The real SE/30 settles the speed of the cell test, which MAME does not time as the board's RAM does: it goes to "For the real SE/30" in SPEC.md.
