# M1 Hello — Implementation Plan

Done on 2026-11-21. The phases and the expected screens are in git history (commit 90af95f); the code and `tests/cases/` are the truth.

Design: [HELLO_DESIGN.md](HELLO_DESIGN.md)
Spec: [HELLO.md](HELLO.md)

| Phase | Description | Status |
|-------|-------------|--------|
| 1 | Build, ROM set, MAME headless | Done 2026-11-21 |
| 2 | Text, the bench, the clean case | Done 2026-11-21 |
| 3 | ROM checksum | Done 2026-11-21 |
| 4 | Video RAM data and address lines | Done 2026-11-21 |
| 5 | Video RAM cells | Done 2026-11-21 |
| 6 | Docs, for the real SE/30, and the picture | Done 2026-11-21 |

Build gate: `make`
Test gate:  `make test`

## Implementation notes

**Phase 1** (2026-11-21):

- **Tools**, installed after Fred updated the Command Line Tools to 27.2: `m68k-elf-binutils` 2.47 and `m68k-elf-gcc` 16.2.0 built from source, `mame` 0.289 from a bottle. MAME is the tag the design cites.
- **A third ROM file.** `mame macse30 -rompath build/roms -verifyroms` asks for three files, not two:
  - `97221136.rom` and `se30vrom.uk6`: "INCORRECT CHECKSUM", as expected;
  - `342s0440-b.bin` (1024 bytes): "NOT FOUND (adbmodem)". It is the firmware of the ADB modem's PIC1654S (`adbmodem.cpp:30-33`, mame0289), and a missing file is fatal: "Required files are missing, the machine cannot be run."

  The Makefile writes it as 1024 zeros, or copies `$(ADBROM)` when set, as for the video ROM. It cannot disturb the 68030:
  - the modem's reset output is not connected (`macii.cpp:1016-1021`);
  - its interrupt only sets `m_adb_irq_pending` (`macii.cpp:149`), and M1 never lowers the interrupt mask;
  - it drives VIA1 CB1 and CB2, which M1 never reads.

  On the PIC, 0x000 is NOP. Design §2 ("ROM files") and §8 are corrected by this note. SPEC.md gets it in phase 6.
- **Headless execution** (design §9 command, a throwaway script that snapshots at 1 s of emulated time): it ends by itself in 3 s of wall time. MAME prints the three "WRONG CHECKSUMS" and "WARNING: the machine might not run correctly", with no key wait. `screen:snapshot` returns nil and writes a 512×342 RGB PNG under `-video none`, so the PNG path stands and the PBM fallback is not needed. All 175 104 pixels are black: the image's code ran.
- **`make run MAMEFLAGS="-str 3"`**: the window opens, "Average speed: 100.01% (2 seconds)", and MAME exits 0 by itself.
- **Open points 1 and 2 of SPEC.md**:
  - MAME accepts our image and zeros for the video ROM and the ADB modem ROM, with a warning and no key wait.
  - The headless snapshot works.
- `TEXT0` and `CRC_STORED` are written in `hw.inc` as plain numbers, with their formula in a comment: gas could read a parenthesised expression as an addressing mode.

**Phase 2** (2026-11-21):

- `report` ends with `bra halt`, not by falling into it: `halt` is in `start.S` and `report` in `report.S`.
- `report.S` positions `CUR` on a row with a macro `AT row, col`.
- `screen.py` was checked first on pictures drawn from the expected screen with PNG filters 0, 1 and 2, then on MAME's own picture. The clean case passed at its first execution, in 5 s for `make test`, and the picture was looked at.
- `.gitignore` also ignores `__pycache__/`.
- `draw_hex` came with the other text routines in phase 2, not in phase 3.

**Phase 3** (2026-11-21):

- `crc32` takes 0.586 s of emulated time. It was measured as the time of the first write to video RAM, which `clear` makes right after it, by a throwaway write tap. The design's estimate was about 0.5 s.
- Both cases passed at their first execution.

**Phase 4** (2026-11-21):

- All ten cases passed at their first execution. A deliberately wrong expectation (bit 6 for bit 5) was checked to fail with a readable diff, and the picture of `vram-many-bits` was looked at.
- **Time**: the first video RAM write is at 0.586 s and the last at 0.611 s of emulated time (clean case, measured with a throwaway write tap). `SECONDS` is 2: twice 0.611 rounded up, which is also the minimum. `make test` takes 7 s of wall time for the ten cases.
- `report.S` uses macros for the lines drawn many times (`DATA_BITS`, `MORE`, `TEXT`, `COLUMN`, `VRAM_FAULT`): `report` is level 0 and cannot call a level-1 routine of its own.
- `vram_cells` stays out of `vram.S` until phase 5.

**Phase 5** (2026-11-21):

- All 13 cases passed at their first execution, in 9 s of wall time for `make test`. The picture of `vram-cells` was looked at.
- **A path no case covers**: a cell that fails on its second pattern. A one-off case, with a tap clearing bit 4 of `FE00 1230`, drew `bad cell FE00 1230: wrote FFFFFFFF, read FFFFFFEF`, as it should. It was not kept: the bad cell line is already a case.
- **Time**: the last video RAM write is now at 0.885 s of emulated time. `SECONDS` stays 2.

**Phase 6** (2026-11-21):

- `docs/STYLE.md` written from design §4, with what the phases added: constants as plain numbers, `.Lname\@` labels, report macros, `bra halt`. A rule about apostrophes in comments was dropped after a check showed cpp accepts them.
- `AGENTS.md`, "Build and test": the commands as they are, `VROM`, `ADBROM`, `MAMEFLAGS`, the case format.
- `docs/SPEC.md`:
  - hardware facts cited at `mame0289` lines, with new rows for the reset state, the registers after reset and unmapped reads;
  - the third ROM file;
  - open points 1, 2, 10 and half of 11 answered, 14 and 15 added;
  - M1 marked done.

  "For the real SE/30" has no new row: its rows 1 and 2 cover what M1 relies on.
- `docs/m1-hello/clean.png` saved from the clean case and looked at: frame whole, text sharp, 3 blank lines above and below, nothing shifted.
- `make test` passes in the repo and in a clean clone (13 of 13). `make run MAMEFLAGS="-str 3"` opens the window and exits 0 by itself.
