# macse30diag

> **This project was written by an AI.** The code, the tests and the documents were written by Claude (Anthropic's AI) in Claude Code. A human, Fred, decided what to build, reviewed it and ran it on a real SE/30. If you are allergic to AI-written code, you can stop reading here, no hard feelings.

A diagnostic ROM for the **Macintosh SE/30**. It goes on a programmable ROM SIMM in place of the Apple ROM. It tests the logic board, then writes what is wrong on the Mac's own screen, naming chips by the positions printed on the board, down to the data bit or address line. You need no second computer, no serial cable and no keyboard.

It is meant for boards damaged by leaking capacitors, where "no boot" or "stripes on the screen" says little about which trace is broken.

![The report on a healthy SE/30, in MAME](docs/m7-real/clean.png)

## Download

**[macse30diag-simm.zip](https://github.com/fstark/macse30diag/releases/latest/download/macse30diag-simm.zip)**: the latest release, ready to flash.

The zip holds the four chip files, `uc1.bin` to `uc4.bin` (512 KB each), and a short text file with the version and the ROM's checksum.

## Status

Version 0.7.

- It has been tested in the [MAME](https://www.mamedev.org) emulator (0.289), with 85 test cases. Most of them inject a fault: a stuck or open data line, a dead address line, a silent chip, a bad RAM cell, a clock that does not tick.
- It has been run on one healthy SE/30, where every line passes.
- **It has never been run on a broken board.** Reports from real repairs are very welcome, especially a photo of the screen with a description of the fault you found.
- Known gaps:
  - The sound chip's playback speed and its interrupt are not checked on real hardware yet. The test beep plays, but its line only says the chip's memory works.
  - The position printed on the board next to the video shift register (the 74LS166) is not known yet. Pattern 5 below names the chip only by its type.

## What you need

- **A programmable ROM SIMM for the SE/30** made of four flash chips of 512 KB each, such as a ROM-inator, which is the one this was tested on.
- A way to program its chips: an EPROM programmer for the chips one by one, or a ROM SIMM programmer.
- Each file is one chip, one byte of each 32-bit word:

  | File | Data lines |
  |---|---|
  | `uc4.bin` | D24-D31 |
  | `uc3.bin` | D16-D23 |
  | `uc2.bin` | D8-D15 |
  | `uc1.bin` | D0-D7 |

  If you have the Apple ROM as four files for your SIMM, these go in the same order.

The ROM fills 256 KB and is repeated to fill the SIMM's 2 MB, as the Apple ROM is.

## Using it

1. Put the ROM SIMM in the SE/30. A disk drive, a keyboard and a mouse are not needed (if attached, ADB reports them).
2. Power on. The screen fills with a frame and one line per test.
3. The tests repeat until you switch off, and `PASS` counts the passes. Faults that come and go show up over time, and between passes a long RAM test covers all of main RAM, a few MB at a time. The bar at the bottom shows its progress.

Each line starts with its verdict:

| Mark | Meaning |
|---|---|
| ✓ | Every check passed. |
| × | A check failed. The lines under it say what was found. |
| ~ | It failed in some passes and passed in others. The line under it says how often. |
| – | Not tested: something this test needs has failed, and the line says what. |

The evidence lines name what you can measure with a meter on the board:

```
║ × SCSI UI12         registers                                ║
║     data bit 7 reads 0 whatever is written                   ║
║ × Main RAM          SIMM3+4: 4 x 1MB   SIMM1+2: 4 x 256K     ║
║     SIMM3A: data bit 5 reads 1 whatever is written           ║
```

A chip's position is the one printed on the board: letters A to L along the edge with the gold contacts, numbers 1 to 13 up the side (`UI12` is column I, row 12).

### What it tests

In this order. Each test uses only what an earlier one has shown to work.

1. **CPU and ROM**: the code runs at all. If nothing shows on the screen, the problem is here, or in video RAM: CPU, clock, reset, ROM socket.
2. **ROM checksum**: the whole ROM reads back correctly.
3. **Video RAM** (UC6, UC7): data lines, address lines, every cell. It runs with no RAM at all, so its fault shows on the screen it damages, as well as the screen lets it.
4. **VIA1, VIA2** (UK12, UK11): registers, timers, the interrupt reaching the CPU.
5. **Main RAM**: the size of each bank, then data and address lines down to the SIMM socket. A long cell test then runs between passes, over all of RAM.
6. **The rest**: SCC (UG12), SCSI (UI12), sound (UE10), SWIM (UJ11), clock chip (UK4), ADB (UL11), FPU (UI5), video ROM (UK6).

It never writes to a disk or a floppy, and it leaves the clock chip's time and settings alone.

### Screen patterns

Press the **interrupt button** of the programmer's switch to show test patterns. Each press shows the next one, and the sixth press goes back to the report, where the tests carry on.

1. A grid, for size and centring. A thin white line should show outside the black frame on all four sides.
2. Circles, for shape.
3. Fine dots, for focus.
4. White, for brightness.
5. A staircase for the video shift register, the 74LS166 that turns each byte of video RAM into 8 pixels. Each step tests one of its input pins:
   - A pin stuck white empties its step in the top half.
   - A pin stuck black fills its step in the bottom half.
   - The step's label names the pin, and is placed so that a stuck pin never cuts the letters of its own label.

![Pattern 5, the 74LS166 staircase](docs/m7-real/pattern-5.png)

## What it does not do

- It does not boot the Mac. It is a tool for the repair, not a ROM to keep in the machine.
- It contains no Apple code.
- It names chips and signals, not traces. Turning "data bit 7 of the SCSI chip" into a trace on the board is still your meter's job.
- If the CPU cannot run code from the ROM, or cannot write to video RAM at all, the screen stays blank and the ROM cannot say more.

## Building from source

You need:
- GNU make;
- Python 3 (standard library only);
- a GCC cross compiler and binutils for the 68000 family. On macOS, Homebrew's `m68k-elf-gcc` and `m68k-elf-binutils`; on Ubuntu, `gcc-m68k-linux-gnu` and `binutils-m68k-linux-gnu`. The Makefile finds either.

Then:
- `make` builds `build/macse30diag.rom`: 256 KB, with its CRC-32 in the last 4 bytes.
- `make simm` splits it into `build/simm/uc1.bin` to `uc4.bin`.
- `make run` opens the ROM in MAME's window.

`make test` runs every case of `tests/cases/` in MAME, headless, and compares the screen with the expected report. It needs:
- MAME 0.289 (`local.mk` can name it: `MAME = /path/to/mame`);
- the ADB controller's firmware, `342s0440-b.bin`, in `apple/`. It is Apple's, so it is not in this repository.

## How it was made

The project was built in milestones. Each started with a spec, a design and a plan, then an independent review by a fresh AI agent, then the code, tested in MAME before it went near the real Mac. Every hardware fact (an address, a register, a chip's pin) is cited: a datasheet page, a schematic, a line of MAME's source, or a dated reading on the real SE/30.

- [docs/SPEC.md](docs/SPEC.md): what the ROM does and why, the hardware facts with their sources, the open points, and what is still to check on a real board.
- [docs/](docs/): one folder per milestone, with its design and plan.
- [GLOSSARY.md](GLOSSARY.md): the words used on the screen and in the code.
- [AGENTS.md](AGENTS.md): the instructions the AI works under.

## Licence

MIT, see [LICENSE](LICENSE). The font is unscii-8 by viznut, public domain ([font/README.md](font/README.md)).

Apple, Macintosh and Macintosh SE/30 are trademarks of Apple Inc. This project is not affiliated with Apple.
