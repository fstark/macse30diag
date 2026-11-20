# M1 Hello — Spec

The first milestone of [SPEC.md](../SPEC.md): the toolchain and the bench, then steps 1 to 3 of the ladder, drawn on the screen in the frame.

## What it adds

- **The toolchain**: `m68k-elf-binutils`, `m68k-elf-gcc` and `mame`, from Homebrew.
- **Three commands**:
  - `make`: `build/macse30diag.rom`, 262 144 bytes, with its checksum.
  - `make test`: every case of M1 against its expected report.
  - `make run`: the image in MAME's window.
- **The bench**: a case runs the image in MAME with no window, with or without an injected fault, saves the picture and stops. A host script turns the picture back into 42 lines of text and compares them with the expected report.
- **Step 1, Start**: the 68030 starts from the image's first 8 bytes. If the line shows at all, the code runs.
- **Step 2, ROM checksum**: a CRC-32 of the image, compared with the value it carries.
- **Step 3, Video RAM**: its data lines, its address lines, then every cell. The screen shows the test patterns while it runs.
- **The report**: the frame, the title, the three lines with their evidence lines, and the summary. Everything is drawn with registers only: no stack, no variable in memory.
- **The font**: the glyphs the ROM uses, taken from unscii-8.

M1 does not touch VIA1, VIA2 or main RAM. It relies on the reset state: page 2 shown, ROM at address 0.

## Decisions

Decided by Fred on 2026-11-21:

- **The tools** are installed from Homebrew at the start of M1.
- **The video ROM.** MAME's `macse30` set needs Apple's video ROM `se30vrom.uk6`, which cannot be in the repo. The bench uses an 8K file of zeros, written by the Makefile. If MAME refuses it, the fallback is Fred's own copy of the set, its path in a Makefile variable, never committed.
- **The frame fills the screen** and is drawn once:
  - the title on row 1;
  - a rule under the title;
  - the test lines from row 3;
  - a rule and the summary line at the bottom.

  The title has no `PASS n` until there are passes (M6). After the summary the CPU stops.
- **A report longer than the frame** cannot happen before main RAM: decided in M3.
- **The ROM checksum** is a CRC-32 of the image except its last 4 bytes, which hold the expected value. A host script writes them after linking. On failure, the line shows the value read and the value expected, and the tests go on.
- **The video RAM test** checks the data lines (a walking bit), then the address lines, then every cell. A failed line gives its evidence line from the table of SPEC.md. Bad cells are listed with address, value written and value read, at most 3, then "and N more bad cells". The summary says why the report stops there.
- **Host scripts** are Python 3 with the standard library only. If that does not do, a virtual environment `venv/` at the repo root, ignored by git.
- **The font** is unscii-8 by viznut ([viznut/unscii](https://github.com/viznut/unscii), commit `257b4dfe`, "clarify license", 2021-02-24). Its README: "You can consider it Public Domain (or CC-0)". It has printable ASCII and every box character of the frame.

Settled in the design on 2026-11-21, told to Fred:

- **Cells are not tested when a data or address line failed**: they would only echo the line fault. The report says so in an evidence line.
- **At most 8 evidence lines per kind** (data bits, address lines), then "and K more …", so the report fits the frame.
- **A bad cell counts once**, and its line is `bad cell FE00 7C10: wrote 00000000, read 00000080`.
- **The results of steps 1 to 3 live in registers**: all 16, plus the 68030's USP and MSP for the bad cells.

## The screens

With no fault:

```
╔══════════════════════════════════════════════════════════════╗
║ SE/30 DIAG 0.1                                               ║
╟──────────────────────────────────────────────────────────────╢
║ CPU and ROM       code is running                         OK ║
║ ROM checksum      3A7F19C2                                OK ║
║ Video RAM         64K                                     OK ║
║                                                              ║
  ... rows 7 to 38 empty inside the frame ...
╟──────────────────────────────────────────────────────────────╢
║ No fault. Nothing more is tested in this version.            ║
╚══════════════════════════════════════════════════════════════╝
```

The checksum shown is the image's own. The design gives the exact lines for each fault.

A ROM fault:

```
║ ROM checksum      3A7F19C2, expected 5B11E004           FAIL ║
```

A video RAM line fault:

```
║ Video RAM         64K                                   FAIL ║
║   data bit 5 reads 0 whatever is written                     ║
║   cells not tested: a data or address line failed            ║
...
║ 1 fault. The report stops here: later tests need video RAM.  ║
```

A bad cell:

```
║ Video RAM         64K                                   FAIL ║
║   bad cell FE00 7C10: wrote 00000000, read 00000080          ║
```

## What the tests show

| Case | Fault | Shows |
|---|---|---|
| clean | none | the layout, the frame, the three OK lines |
| ROM bit | one bit of the image, outside the code, flipped on read | the checksum line fails and the tests go on |
| video RAM data bit | one data bit stuck at 0, stuck at 1, inverted, or following another | its evidence line, and the cells not tested |
| video RAM, many data bits | 10 data bits stuck | 8 lines and "and 2 more data bits fail" |
| video RAM address line | two areas of video RAM read as one | its evidence line |
| video RAM, many address lines | 10 lines with no effect | 8 lines and "and 2 more address lines fail" |
| video RAM bad cell | one cell reads wrong | the bad cell line |
| video RAM, many bad cells | 5 cells read wrong | the 3 cells and "and 2 more bad cells" |
| ROM and video RAM | both faults | "2 faults" |

Faults are injected on reads only, so the picture MAME keeps stays clean and can still be read (SPEC.md, "Cases").

For the real SE/30, M1 adds nothing new to the list of SPEC.md: its first two rows (the chip split, and the facts of steps 1 to 3) already cover it.

## Done when

- `make`, `make test` and `make run` work from a clean checkout once the tools are installed.
- Every case above gives its expected report.
- MAME's picture of the clean case is saved here and has been looked at.
