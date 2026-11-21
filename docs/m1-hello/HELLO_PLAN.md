# M1 Hello — Implementation Plan

Design: [HELLO_DESIGN.md](HELLO_DESIGN.md)
Spec: [HELLO.md](HELLO.md)

| Phase | Description | Status |
|-------|-------------|--------|
| 1 | Build, ROM set, MAME headless | Done 2026-11-21 |
| 2 | Text, the bench, the clean case | Done 2026-11-21 |
| 3 | ROM checksum | Done 2026-11-21 |
| 4 | Video RAM data and address lines | Done 2026-11-21 |
| 5 | Video RAM cells | Done 2026-11-21 |
| 6 | Docs, for the real SE/30, and the picture | |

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

---

## The expected screens

Every case file is `fault:` lines, a line `---`, then the 42 rows below. Rows 0, 2, 39 and 41 are the frame's edges and rules:

```
╔══════════════════════════════════════════════════════════════╗
╟──────────────────────────────────────────────────────────────╢
╚══════════════════════════════════════════════════════════════╝
```

Every other row is `║ ` + 60 columns of text + ` ║`. The rows below give the 60 columns, padded with spaces. A row not listed is empty.

**`clean`**, in M1's final form:

| Row | Text |
|---|---|
| 1 | `SE/30 DIAG 0.1` |
| 3 | `CPU and ROM       code is running                         OK` |
| 4 | `ROM checksum      {STORED}                                OK` |
| 5 | `Video RAM         64K                                     OK` |
| 40 | `No fault. Nothing more is tested in this version.` |

**The other cases**: the rows that differ from `clean`.

| Case | Row | Text |
|---|---|---|
| `rom-bit` | 4 | `ROM checksum      {CRC_RD}, expected {STORED}           FAIL` |
| | 40 | `1 fault. Nothing more is tested in this version.` |
| `vram-stuck-0` | 5 | `Video RAM         64K                                   FAIL` |
| | 6 | `  data bit 5 reads 0 whatever is written` |
| | 7 | `  cells not tested: a data or address line failed` |
| | 40 | `1 fault. The report stops here: later tests need video RAM.` |
| `vram-stuck-1` | 5, 7, 40 | as `vram-stuck-0` |
| | 6 | `  data bit 30 reads 1 whatever is written` |
| `vram-invert` | 5, 7, 40 | as `vram-stuck-0` |
| | 6 | `  data bit 12 does not follow writes` |
| `vram-short` | 5, 7, 40 | as `vram-stuck-0` |
| | 6 | `  data bits 3 and 9 move together` |
| `vram-short-low` | 5, 6, 7, 40 | as `vram-short` |
| `vram-many-bits` | 5, 40 | as `vram-stuck-0` |
| | 6 to 13 | `  data bit N reads 0 whatever is written`, N = 0 to 7 |
| | 14 | `  and 2 more data bits fail` |
| | 15 | `  cells not tested: a data or address line failed` |
| `vram-alias` | 5, 7, 40 | as `vram-stuck-0` |
| | 6 | `  address line 9 has no effect` |
| `vram-many-lines` | 5, 40 | as `vram-stuck-0` |
| | 6 to 13 | `  address line N has no effect`, N = 2 to 9 |
| | 14 | `  and 2 more address lines fail` |
| | 15 | `  cells not tested: a data or address line failed` |
| `vram-cell` | 5, 40 | as `vram-stuck-0` |
| | 6 | `  bad cell FE00 7C10: wrote 00000000, read 00000080` |
| `vram-cells` | 5, 40 | as `vram-stuck-0` |
| | 6 | `  bad cell FE00 0104: wrote 00000000, read 00000001` |
| | 7 | `  bad cell FE00 4404: wrote 00000000, read 00000001` |
| | 8 | `  bad cell FE00 9000: wrote 00000000, read 00000001` |
| | 9 | `  and 2 more bad cells` |
| `rom-and-vram` | 4 | as `rom-bit` |
| | 5, 6, 7 | as `vram-stuck-0` |
| | 40 | `2 faults. The report stops here: later tests need video RAM.` |

The faults of each case are in HELLO_DESIGN.md §9. Phases 2 and 3 use an early form of `clean`, given in their sections.

---

## Phase 1 — Build, ROM set, MAME headless

The pieces of the fence that exist before any text: an image that builds and carries its CRC, a ROM set MAME accepts, and a headless MAME execution that saves the picture. It settles unverified facts 1 and 2 of the design, and open points 1 and 2 of SPEC.md.

### 1.1 — Tools

```sh
HOMEBREW_NO_AUTO_UPDATE=1 brew install m68k-elf-binutils m68k-elf-gcc mame
```

- Homebrew is in `~/homebrew`, so all three build from source, which takes a long time. Run the install in the background.
- It needs current Command Line Tools. On 2026-11-21 they were too old (26.6) and Fred was asked to update them.
- Afterwards `m68k-elf-as`, `m68k-elf-gcc`, `m68k-elf-ld`, `m68k-elf-objcopy` and `mame` are on the PATH. If one is missing, stop: phase 1 is skipped and the rest depend on it.

### 1.2 — Image

- `src/hw.inc`: the constants of design §2 and §3:
  - `ROM_BASE = 0x40000000`, `ROM_SIZE = 0x40000`, `CRC_OFFSET = 0x3FFFC`;
  - `VRAM = 0xFE000000`, `VRAM_SIZE = 0x10000`, `PAGE2 = 0xFE008000`, `PIC = 0xFE008040`;
  - `LINE = 64`, `ROWSTRIDE = 512`, `TEXT0 = PIC + 3*64`.
- `src/regs.inc`: the register names of design §4 and the four macros `CALL1 RET1 CALL2 RET2`, with the `\@` labels of design §4.
- `src/rom.ld`: design §8.
- `src/start.S`:
  - `.vectors`: SSP 0, PC `start`, then 254 times `halt`;
  - `start`: `move.w #0x2700,%sr`, then fill page 2 with `0xFFFFFFFF` (all black), then `halt`.
  - Every register is written before it is read (design §4).
- `tools/crc.py`:
  - `table OUT.S`: 256 `.long`s of the reflected table;
  - `stamp IMAGE`: writes `zlib.crc32(image[:0x3FFFC])` big-endian at `0x3FFFC`;
  - `check IMAGE`: exits 0 if the stored value matches.
- `Makefile`:
  - `all`: the image, design §8;
  - `roms`: `build/roms/macse30/97221136.rom`, and `se30vrom.uk6` as 8192 zeros or a copy of `$(VROM)` when it is set;
  - `run`, with `MAMEFLAGS` and the `build/run/` directories of design §8;
  - `clean`;
  - `test`: phase 2 fills it in. Until then it runs `tools/crc.py check`.
- `.gitignore`: `build/`, `venv/`.

### 1.3 — MAME, by hand

Execute each of these and record what it printed in the implementation notes:

- `mame macse30 -rompath build/roms -verifyroms`: are only the two files asked for, and are they "bad" rather than missing?
- The headless command of design §9, with a throwaway script that waits 1 s of emulated time, calls `screen:snapshot("<abs path>/smoke.png")` and exits. It keeps its frame subscription in a global.
- `make run MAMEFLAGS="-str 3"`: the window opens and MAME ends by itself.

The headless execution must end by itself within seconds and leave a 512×342 PNG whose pixels are all black.

If MAME refuses the zeros as video ROM, stop and ask Fred for `VROM`. If `screen:snapshot` writes nothing under `-video none`, use the design's fallback: `screen:pixels()` written as PBM (P4) by Lua. Then `screen.py` reads PBM instead of PNG, and the implementation notes say so.

### Fence

- [ ] `make` writes `build/macse30diag.rom`, 262 144 bytes; `tools/crc.py check` passes
- [ ] `make test` passes (the CRC check)
- [ ] The three MAME executions are recorded in the notes; SPEC.md open points 1 and 2 are answered there
- [ ] Commit: `"m1: phase 1 — build, ROM set, MAME headless"`

---

## Phase 2 — Text, the bench, the clean case

The text routines, the font and the whole bench, fenced by the first real case.

### 2.1 — Font

- `font/unscii-8.hex`: the lines of `fontfiles/unscii-8.hex` at viznut/unscii commit `257b4dfe` for U+0020 to U+007E and the nine box characters of design §4, unchanged.
- `font/README.md`:
  - the source URL and the commit;
  - the README's licence sentence quoted at that commit ("You can consider it Public Domain (or CC-0) except for the files derived from or containing parts of Roman Czyborra's Unifont project …", which unscii-8 is not), and `src/unscii.txt`'s "Everything made by me (viznut) is in the Public Domain.";
  - the list of characters.
- `tools/font.py`:
  - `CODES`: code → Unicode, 1 to 9 for `═ ║ ╔ ╗ ╚ ╝ ─ ╟ ╢`, and `0x20`–`0x7E` as themselves;
  - `glyphs()`: code → 8 bytes;
  - `main OUT.S`: writes `font:` as 128 × 8 `.byte`s, blank where there is no glyph.

### 2.2 — Text routines (`src/text.S`)

`draw_char`, `draw_text`, `draw_dec`, `column`, `newline`, `frame` and `clear`, as design §4. `draw_hex` and `draw_addr` come in phases 3 and 5.

- `draw_char`: `lea font,%a2`, glyph address `%a2 + code*8`, eight `move.b (%a2)+,N*64(CUR)`, `addq.l #1,CUR`.
- Drawing never reads video RAM.

### 2.3 — First report (`src/report.S`, `src/start.S`)

`start` ends with `bra report`. `report` is level 0 (design §4) and falls into `halt`. It draws the following:

- `clear` and `frame`;
- the title, row 1;
- the summary "No fault. Nothing more is tested in this version.", row 40;
- the CPU line, row 3.

Strings are `.asciz` in `.rodata`.

### 2.4 — The bench

- `tools/screen.py IMAGE`: PNG decoding with `zlib` (colour types 2 and 6, 8 bits, filters 0–4), or PBM if phase 1 chose it. It prints the 42 rows of design §9 and exits non-zero if the picture is not 512×342.
- `tests/bench.lua`: design §9.
  - `bench.start{out, seconds, faults}`, and the faults `rom_flip`, `vram_stuck`, `vram_invert`, `vram_follow`, `vram_alias` and `vram_cell`.
  - The video RAM faults share one tap.
  - The taps and the frame subscription are kept in a global table.
- `tools/bench.py [CASE…]`:
  - executes every `tests/cases/*.case`, or the cases named, in parallel;
  - gives each case its own `-cfg_directory`, `-nvram_directory` and `-snapshot_directory`, all `build/cases/NAME`;
  - writes `build/cases/NAME/{case.lua,screen.png,screen.txt}`, where `case.lua` does `dofile` of `bench.lua` first, with absolute paths (design §9);
  - substitutes `{STORED}` and `{CRC_RD}`;
  - prints a unified diff for each failing case and exits non-zero on any failure.
- `Makefile` `test`: `all roms`, then `tools/crc.py check`, then `tools/bench.py`.
- `SECONDS` = 3 for now. Phase 4 measures it.

### 2.5 — MAME case

`tests/cases/clean.case`, no `fault:` line. The rows are those of `clean` in "The expected screens", except that rows 4 and 5 are empty.

### Fence

- [ ] `font/`, `tools/font.py`, `tools/screen.py`, `tools/bench.py`, `tests/bench.lua`, `src/text.S` and `src/report.S` exist
- [ ] `make test` passes, with case `clean`
- [ ] Commit: `"m1: phase 2 — text, the bench, the clean case"`

---

## Phase 3 — ROM checksum

### 3.1 — CRC

- `build/crc_table.S` from `tools/crc.py table`, in the Makefile.
- `src/crc.S`: `crc32` (level 1), design §5.2: `CRC_READ` out, scratch only.
- `start` calls it before `report`.

### 3.2 — The line

- `draw_hex` (level 1) in `text.S`.
- `report` draws row 4 as design §6.
- The summary is chosen from the ROM fault. There is no Video RAM fault yet.

### 3.3 — MAME cases

- `clean`: as in "The expected screens", except that row 5 is still empty.
- `rom-bit`: `fault: rom_flip(0x3FF00, 0)`, rows 4 and 40 as listed, row 5 empty.

Record the emulated time of `crc32`, measured with the MAME debugger or a count of video frames, in the notes.

### Fence

- [ ] `src/crc.S`, `draw_hex`
- [ ] `make test` passes, with cases `clean` and `rom-bit`
- [ ] Commit: `"m1: phase 3 — ROM checksum"`

---

## Phase 4 — Video RAM data and address lines

### 4.1 — `vram_lines` (`src/vram.S`)

Design §5.3 and §5.4:

- It starts with `moveq #0` on `VR_ZERO`, `VR_ONE`, `VR_ADDR` and `VR_MISC`.
- Then it sets `VR_ZERO`, `VR_ONE`, `VR_ADDR`, and the data pair in `VR_MISC` bits 0–15.
- It uses scratch registers only, and B+4 for the opposite value.
- The address pair search runs only when no address line failed.

### 4.2 — Report

- The Video RAM line, row 5.
- The evidence lines of design §6 except the bad cells: the data pair, the data bits, "and K more data bits fail", the address pair, the address lines, "and K more address lines fail", and "cells not tested".
- `LOOP` (`%d7`) is used once the ROM line is drawn.
- The summary now counts both faults.
- `start` calls `vram_lines` after `crc32`. The cells come in phase 5.
- `LOOP` holds the bit number in bits 0–7 and the lines drawn in bits 16–23 (design §6). "Does not follow writes" is left out for both bits of the data pair.

### 4.3 — MAME cases

- `clean` in its final form.
- `rom-bit` updated: row 5 now as in `clean`.
- `vram-stuck-0`, `vram-stuck-1`, `vram-invert`, `vram-short`, `vram-short-low`, `vram-many-bits`, `vram-alias` and `vram-many-lines`, with the faults of design §9 and the rows of "The expected screens".
- Measure the emulated time from reset to the summary. Set `SECONDS` to twice that, rounded up to a whole second, at least 2. Record both in the notes.

### Fence

- [ ] `src/vram.S` with `vram_lines`
- [ ] `make test` passes, with `clean`, `rom-bit` and the eight cases above
- [ ] Commit: `"m1: phase 4 — video RAM data and address lines"`

---

## Phase 5 — Video RAM cells

### 5.1 — `vram_cells` (`src/vram.S`)

Design §5.5:

- it starts by writing 0 to USP and MSP;
- the count goes in `VR_MISC` bits 16–31;
- the records go in `CELL1..3`, `CELLS12` (USP) and `CELLS3` (MSP).

`start` calls it when `VR_ZERO | VR_ONE | VR_ADDR` is 0.

### 5.2 — Report

- `draw_addr` (level 1) in `text.S`.
- The bad cell lines and "and K more bad cells". The wrote value comes from the pattern index.

### 5.3 — MAME cases

`vram-cell`, `vram-cells` and `rom-and-vram`, with the faults of design §9 and the rows of "The expected screens". Re-measure the time to the summary, and raise `SECONDS` if needed.

### Fence

- [ ] `vram_cells`, `draw_addr`
- [ ] `make test` passes, with all 13 cases
- [ ] Commit: `"m1: phase 5 — video RAM cells"`

---

## Phase 6 — Docs, for the real SE/30, and the picture

- `docs/STYLE.md`: design §4 (source, names, levels, register allocation as M1's), with what the phases changed.
- `AGENTS.md`, "Build and test": drop "Nothing builds yet"; the three commands as they now are, `VROM` and `MAMEFLAGS`, and the tools.
- `docs/SPEC.md`:
  - **Hardware facts used**: cite `mame0289` lines for the rows M1 checked (design §2).
  - **Open points**:
    - answer 1, 2, 10 and the M1 half of 11;
    - add 14: "Which video RAM chip holds which data bit: from the schematic";
    - add 15: "The 68030's reset state, USP and MSP, from the MC68030 User's Manual by page (design §2, unverified fact 3). MAME implements them; a healthy board never exercises USP and MSP."
  - **For the real SE/30**: no new row (design §9).
- Save `build/cases/clean/screen.png` as `docs/m1-hello/clean.png`. Look at it (the Read tool shows images), and check it against the clean screen: frame whole, text sharp, nothing shifted.
- From a clean checkout: `git clone . build/checkout && make -C build/checkout test`.

### Fence

- [ ] The docs above are changed, and `docs/m1-hello/clean.png` exists and was looked at
- [ ] `make test` passes, in the repo and in the clean checkout
- [ ] `make run MAMEFLAGS="-str 3"` ends by itself
- [ ] Commit: `"m1: phase 6 — docs, for the real SE/30, and the picture"`
