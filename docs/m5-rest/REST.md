# M5 The rest — Spec

The fifth milestone of [SPEC.md](../SPEC.md): the last chips of step 6. They are the sound chip (UE10), the floppy controller (SWIM, UJ11) and its drives, the clock chip (UK4), ADB (UL11), the FPU (UI5) and the video ROM (UK6). Each gets a line of the report, with its evidence lines.

## What it adds

- **The sound chip (UE10)**:
  - Its memory, register and data lines, named by the chip's pins.
  - Its interrupt to VIA2, and its clock, measured against VIA1.
  - Then, on the first pass only and only if the chip passed, a short tone that the person at the board listens for. Leaking capacitors usually damage the sound section first, so this test goes as deep as the CPU can reach.
- **The floppy controller (SWIM, UJ11)**: its registers, then whether a drive answers on each connector (J8 internal, J6 external). Only the drive's status lines are read: no motor, no head movement, no eject, nothing written.
- **The clock chip (UK4)**:
  - Its 1 Hz signal to VIA1, and its seconds, which must advance.
  - The date and time it holds, which show whether its battery kept them.
  - One write at the end, which turns its write protection on.
- **ADB (UL11)**: the controller answers, then it asks the keyboard and the mouse who they are and names what answered.
- **The FPU (UI5)**: its registers, through all 32 data lines (the FPU is the only chip besides RAM on D0-D23), then a computation.
- **The video ROM (UK6)**: its identification block and its checksum, as the Mac's own ROM checks it.
- **Six lines in the report**, after SCSI. The title is `SE/30 DIAG 0.5`.

## Decisions

Decided by Fred on 2026-11-21:

- **The tests use the real ADB firmware.** MAME runs the ADB controller's own Apple firmware (`342s0440-b.bin`), so with zeros it is dead. Fred's copy lives in `apple/` at the root of the repo, ignored by git, and the build takes it from there. Its checksum matched MAME's (CRC `cffb33eb`), checked on 2026-11-21.
- **The video ROM in the tests is our own stand-in**, written by the build: our own bytes, ending in the identification block the real one ends with (test pattern and checksum). Every case uses it. One more case uses Fred's real video ROM (`apple/se30vrom.uk6`, CRC `b74c3463`, matched on 2026-11-21) when it is there.
- **The clock chip is read, then write-protected.**
  - The test reads the seconds, twice.
  - At the end it writes one thing: write protection on. That is the "final write" Apple asks for after every read (Inside Macintosh III, p.III-38), so that the clock chip does not run its battery down. The time and the settings stay as they were.
  - Rule 4 of SPEC.md becomes "the clock chip's time and settings are left alone".
- **The clock line shows the date and time** the chip holds. A date before 1989 (the SE/30's year) means the clock lost its time: the line says the battery BT1 may be flat. That is not a board fault: no ×.
- **A tone from the speaker** on the first pass, once the sound chip has passed: the amplifier and the speaker cannot be read back, but the person at the board can hear them. If no tone is heard, the line under the sound line names the parts to check.
- **The floppy drives are asked whether they are there**, through their status lines only. A missing drive is not a fault: the line says which connector has none.
- **The ADB line names what answered**: `controller, keyboard, mouse`. A missing keyboard or mouse is not a fault. No key press is ever needed.
- **The FPU line does not name the chip.** MAME's FPU answers as a 68881, while the board's is a 68882. A board with no FPU, or a dead one, gets `no answer`.
- **The sound chip's evidence names its pins** (`UE10 pin 17 (D29)`), as video RAM's does. The pins come from the schematic and are checked on Fred's board in M7.
- **The sound chip's clock is measured** and shown on its line. A clock that never runs gets an evidence line that names what drives it.

## What the tests show

| Case | Fault | Shows |
|---|---|---|
| clean | none | the six lines ✓ |
| sound data pin | a data pin of UE10 stuck | the pin, by number and name |
| sound address pin | an address pin of UE10 with no effect | the pin |
| sound silent | UE10 reads the same whatever is written | `no answer` |
| sound interrupt | never reaches VIA2 | its line |
| sound clock | never consumes a sample | the clock line |
| SWIM data line, register line, silent | as for the other chips | its evidence line |
| no drive | a connector with no drive | the line names it, still ✓ |
| clock chip stopped | its seconds do not advance, or no 1 Hz | its line |
| clock chip battery | the date reads before 1989 | the battery line, still ✓ |
| ADB dead | the controller never answers | `no answer` |
| ADB device | no keyboard, or no mouse | named on the line, still ✓ |
| video ROM data line, address line, contents | as read through UK6 | its evidence line |
| video ROM real | Fred's real file | ✓ with Apple's checksum |

The FPU cannot be faulted in MAME (it is inside MAME's CPU, off the bus): its failure lines go to the M7 list.

For the real SE/30, M5 adds rows to SPEC.md's list: the tone, each chip's real behaviour where MAME's model is not the chip (the sound chip's memory and clock, the FPU's answer, the ADB controller's timing), the drives' status lines, and the clock's write protection.

## Done when

- `make test` passes, with every case of the design.
- The clean case reads as the design says, and MAME's picture of it is saved here and has been looked at.
- SPEC.md's hardware facts, open points and "For the real SE/30" carry what M5 learned.
