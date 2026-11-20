# M1 Hello — Detailed Design

Implements the specification in [HELLO.md](HELLO.md), within the ladder and rules of [SPEC.md](../SPEC.md).

---

## 1. Files

```
Makefile
src/
  rom.ld          linker script: one 256K image at $4000 0000
  regs.inc        register allocation, call macros (cpp #define + gas .macro)
  hw.inc          addresses of section 2, screen geometry of section 3
  start.S         vectors, reset entry, the sequence of steps 1 to 3, halt
  crc.S           step 2: crc32 routine
  vram.S          step 3: data lines, address lines, cells
  text.S          clear, draw_char, draw_text, draw_hex, draw_addr, draw_dec, frame, newline, column
  report.S        the strings and the M1 report: summary, lines, evidence lines
  font/unscii-8.hex   the glyphs used, copied from unscii-8
  font/README.md      source, commit, licence quote
tools/
  font.py         font/unscii-8.hex -> build/font.S (glyph table indexed by code)
  crc.py          `table` -> build/crc_table.S; `stamp` and `check` the image's CRC
  screen.py       PNG of the screen -> 42 lines of text, with the same font file
  bench.py        executes the cases in MAME, compares with the expected reports
tests/
  bench.lua       loaded by MAME: the faults, the wait, the snapshot, the exit
  cases/*.case    one case: its faults and its expected report
docs/m1-hello/clean.png   MAME's picture of the clean case
```

- **Split**: one file per ladder step, plus text and report. `report.S` holds every string, so the words of the screen are in one place.
- **Generated**: the font and the CRC table come from host scripts into `build/`, so the hex file is the font's only copy.
- **Python**: everything in `tools/` uses the standard library only (HELLO.md, decisions).

## 2. Hardware Used

All MAME citations are tag `mame0289`. `macii.cpp` is `src/mame/apple/macii.cpp`, and `m68kcpu.cpp` is in `src/devices/cpu/m68000/`.

| What | Value | Source |
|---|---|---|
| Reset fetch | the 68030 loads SSP from the 32 bits at 0, then PC from the 32 bits at 4 | `m68kcpu.cpp:870-871` |
| CPU after reset | SR: S=1, M=0, interrupt mask 7. VBR = 0. Caches off (CACR 0), MMU off (TC 0) | `m68kcpu.cpp:1177`, `1181`, `1179`, `2610`, `1158` |
| Registers after reset | MAME zeroes D0-D7, A0-A7, USP and MSP; **the real 68030 leaves them undefined** | `m68kcpu.cpp:2597-2606` |
| Overlay | at reset the ROM is installed read-only at 0 up to its size; nothing turns it off but VIA1 PA4 | `macii.cpp:297`, `756-757`, `442` |
| No RAM | while the overlay is on, nothing but the ROM is mapped below `$4000 0000` | `macii.cpp:297`, `574-705` |
| ROM | 256K at `$4000 0000`, mirrored every 256K to `$4FFF FFFF` | `macii.cpp:895` |
| Video RAM | 64K of RAM at `$FE00 0000`, on the 32-bit big-endian bus: byte, word and long accesses; the byte at `a & 3 = 0` is on D31-D24 | `macii.cpp:914`, `m68030.cpp:22`, `ROM_REGION32_BE` at `macii.cpp:1169` |
| Page shown | page 2 (`+$8000`) after reset, until VIA1 PA6 changes it | `macii.cpp:439`, `760` |
| Picture | starts `$40` into the page, 64 bytes a line, 342 lines; lowest byte address on the left, top bit of a byte on the left, 1 is black | `macii.cpp:214-233` |
| When a write shows | at the next VBLANK, about 60.15 video frames a second | `macii.cpp:58-59`, `1112-1113` |
| Unmapped read | returns 0; no bus error | `addrmap.cpp:771`, `emumem_heun.cpp:8-17` |
| ROM files | `97221136.rom` (256K) and `se30vrom.uk6` (8K). A missing file is fatal, a wrong checksum is a warning | `macii.cpp:1168-1174`, `romload.cpp:568-569`, `667-671`, `592-634`, `674-679` |
| Video ROM | read only by the Mac's own code, never by MAME's video | `macii.cpp:916` and no other use |
| Warning box | a wrong checksum raises a box that waits for a key, unless `-video none` or `-str` below 300 | `ui/ui.cpp:660-665`, `805`, `818-822` |
| FPU | inside the 68030 core, no separate device | `m68030.cpp:24` |
| Taps | a read tap's callback gets the address aligned to 32 bits, the whole long and the mask; what it returns replaces the data; taps on one range stack. A tap object removed by Lua's collector stops | `docs/source/luascript/ref-mem.rst:122-145`, `luaengine_mem.cpp:219-222`, `270-292` |
| Autoboot script | run from a timer at `-autoboot_delay` (0) after each reset | `src/frontend/mame/mame.cpp:317-348` |
| Frame notifier | `emu.add_machine_frame_notifier` returns a subscription; once collected, its callback stops | `luaengine.ipp:595-611`, `src/lib/util/notifier.h:56-61` |

**Unverified facts**, each with the check that settles it:

1. MAME starts `macse30` with our image and an 8K file of zeros, with no other ROM file. *Check*: phase 1, `mame macse30 -verifyroms` and the first headless execution (open point 1).
2. `screen:snapshot(path)` writes the picture under `-video none`, and `-str` ends the session there. *Check*: phase 1. Fallback for the snapshot: `screen:pixels()` written by Lua as a PBM file.
3. **The real 68030** (MC68030 User's Manual, to cite by page):
   - its state after reset is that of the CPU row above;
   - USP and MSP are two 32-bit registers that the supervisor reads and writes (`move.l %usp,An`, `movec %msp,Dn`) with no other effect while SR's M bit is 0.
   
   *Check*: MAME implements them so (`m68k_in.lst:5245-5257`), and the cases with 3 bad cells use both. A healthy board never records a bad cell, so on the real SE/30 only the reset state is seen, by the report showing at all.
4. On the real board, video RAM answers on all 32 data lines, as in MAME. Which chip holds which data bit is open point 14 (new). *Check*: the schematic; on the healthy SE/30 the Video RAM line reads OK.
5. The reset state of the real board: page 2 shown, ROM at 0. *Check*: SPEC.md, "For the real SE/30", row 2.

## 3. Memory Layout

**The image**: `build/macse30diag.rom`, 262 144 bytes, linked at `$4000 0000`, unused bytes `$FF`.

| Offset | Size | What |
|---|---|---|
| `$00000` | 4 | reset SSP: 0 (no stack before M2) |
| `$00004` | 4 | reset PC: `start`, at `$4000 0400` |
| `$00008` | 1016 | vectors 2 to 255: all `halt` |
| `$00400` | | `.text`: code, then `.rodata`: strings, font (1K), CRC table (1K) |
| `$3FFFC` | 4 | CRC-32 of bytes `$00000` to `$3FFFB`, big-endian, written by `tools/crc.py stamp` |

- The vectors are fetched through the overlay at 0 (VBR is 0), which is the same image. A stray exception has no stack and nothing to report: it goes to `halt`, if it gets there at all.
- **Workspace**: none. The image never writes outside video RAM.

**The screen**: text row `r` (0 to 41), column `c` (0 to 63) is the byte at `PIC + (3 + 8r) * 64 + c` and the seven bytes every 64 below it, with `PIC = $FE00 8040`. That puts 336 lines of text in the 342 of the picture, 3 blank lines above and below. `TEXT0 = PIC + 3 * 64` is row 0, column 0.

**Video RAM during step 3**: the tests write everywhere in the 64K. The data and address line tests use only B = `$FE00 0000`, B+4 and B+2^k for k = 0 to 15, all below the picture.

## 4. Conventions and Interfaces

To become `docs/STYLE.md` once confirmed.

- **Source**: GNU as, Motorola syntax, registers written with `%` (`%d0`, `%sr`), hex constants `0x2700`. `$` is not hex in GNU as for m68k outside MRI mode.
  - Files are `.S`, run through cpp by `m68k-elf-gcc -c -m68030`.
  - cpp is used only for `#include` and `#define` of constants and register names. Macros are gas `.macro`, as `#` is cpp's.
- **Names**: `snake_case` labels, `UPPER_CASE` constants, `1:` local labels for loops. Comments start with `|`, and `;` separates statements.
- **Every register is written before it is read.** MAME zeroes them at reset, the real 68030 does not, so a missing clear passes every case and fails on the board.
- **No stack before M2.** A call puts its return address in a register:

  | Level | Called with | Returns with | Who |
  |---|---|---|---|
  | 0 | `bra` | never: ends in `halt` | `report`, the tail of the main sequence |
  | 1 | `CALL1 label` | `RET1` = `jmp (%a6)` | routines called from `start` or `report` |
  | 2 | `CALL2 label` | `RET2` = `jmp (%a5)` | leaves called from level-1 routines |

  ```asm
  .macro CALL1 label
          lea     .Lret\@(%pc),%a6
          bra     \label
  .Lret\@:
  .endm
  ```

  - `CALL2` is the same with `%a5`. The macro's label is unique (`\@`), so it never captures a loop's `1b`.
  - A leaf calls nothing. No routine is called at a level other than its own.

**Register allocation** (`regs.inc`), fixed for the whole of steps 1 to 3:

| Register | Name | Use |
|---|---|---|
| `%d0 %d1 %d2 %a0 %a2` | | scratch: any routine destroys them |
| `%a5 %a6` | | return addresses, levels 2 and 1 |
| `%a1` | `CUR` | the text cursor: every text routine takes it and returns it moved |
| `%d7` | `CRC_READ` | step 2: the CRC read. From the Video RAM line on, `LOOP`: the evidence loops (section 6) |
| `%d6` | `VR_ZERO` | bit n set: data bit n read 0 when written 1 |
| `%d5` | `VR_ONE` | bit n set: data bit n read 1 when written 0 |
| `%d4` | `VR_ADDR` | bits 0-15: address line n has no effect. Bit 31: a pair moves together; bits 16-19 and 20-23: its two lines |
| `%d3` | `VR_MISC` | bit 15: a data pair moves together; bits 0-4 and 8-12: its two bits. Bits 16-31: the number of bad cells |
| `%a3 %a4 %a7` | `CELL1..3` | the value read from bad cells 1 to 3 |
| `USP` | `CELLS12` | bits 0-15 and 16-31: cells 1 and 2, as long index (bits 0-13) and pattern index (bits 14-15) |
| `MSP` | `CELLS3` | bits 0-15: cell 3, the same way |

- `%a7` is free because there is no stack.
- USP takes only an address register (`move.l %usp,%a0`); `movec` takes either kind for MSP. They are reached only in `vram.S` and `report.S`.
- `and`, `or` and `eor` take no address register as source: masks live in data registers.
- How M2's C gets these results is M2's design.

**Routines** (`text.S`). Each takes `CUR` and leaves it after what it drew. Each destroys all the scratch registers.

| Routine | Level | Takes | Draws |
|---|---|---|---|
| `draw_char` | 2 (leaf) | `%d0.b` code | one glyph; `CUR` += 1 |
| `draw_text` | 1 | `%a0` NUL-ended string | the string |
| `draw_hex` | 1 | `%d1` value | 8 hex digits |
| `draw_addr` | 1 | `%d1` value | `XXXX XXXX` |
| `draw_dec` | 1 | `%d1.w` value | decimal, no leading zeros |
| `column` | 1 | `%d0` column inside the frame | nothing; `CUR` moves to that column of its row |
| `newline` | 1 | | nothing; `CUR` moves to column 0 inside the frame, next row |
| `frame` | 1 | | the frame, both rules; `CUR` at row 1, column 0 inside |
| `clear` | 1 | | writes 0 to all of page 2; destroys `CUR` |

- "Column 0 inside the frame" is screen column 2.
- `column` and `newline` find the row from `CUR - TEXT0` with `divu.w #512`. The dividend is at most 21 055, so the quotient fits.
- **Drawing never reads video RAM**: an injected read fault cannot spoil the picture, and a real one spoils it no more than its writes do.

**Codes**: the strings are ASCII. The frame's box characters get codes 1 to 9: `═ ║ ╔ ╗ ╚ ╝ ─ ╟ ╢`. The glyph table has 128 entries of 8 bytes, and a code with no glyph is blank. `tools/font.py` and `tools/screen.py` read the same list, in `tools/font.py`.

## 5. Routines

### 5.1 Start (`start.S`)

```
start:  move.w  #0x2700,%sr       | interrupts off (already so after reset)
        CALL1   crc32             | step 2: CRC_READ
        CALL1   vram_lines        | step 3: clears and sets VR_ZERO, VR_ONE, VR_ADDR, VR_MISC
        if VR_ZERO|VR_ONE|VR_ADDR == 0: CALL1 vram_cells    | clears USP, MSP; count and CELLs
        bra     report            | level 0, section 6
halt:   stop    #0x2700
        bra     halt
```

Step 1 has no check of its own: if the report shows, the code ran.

### 5.2 ROM checksum (`crc.S`)

CRC-32 as zlib's: reflected polynomial `0xEDB88320`, start `0xFFFFFFFF`, final inversion. It covers `$4000 0000` to `$4003 FFFB`, a byte at a time, through the 256-long table in the image.

```
crc = ~0
for each byte b: crc = table[(crc ^ b) & 0xFF] ^ (crc >> 8)
CRC_READ = ~crc
```

- Registers: `%a0` pointer, `%a2` table, `%d0` crc, `%d1` byte and index, `%d2` count.
- It reads at `$4000 0000`, not through the overlay at 0, so the case's tap sees it.
- No wait. About 30 cycles a byte, so about 0.5 s at 15.67 MHz: to be measured in phase 3.

### 5.3 Video RAM data lines (`vram.S`, `vram_lines`)

`vram_lines` starts with `moveq #0` on `VR_ZERO`, `VR_ONE`, `VR_ADDR` and `VR_MISC`.

B = `$FE00 0000`. After each write that a read will check, the opposite value goes to B+4, so an open line cannot read back the value just written (SPEC.md, the register walk).

```
for n in 0..31:
  write 1<<n to B, ~(1<<n) to B+4, read r:      if bit n of r is 0: VR_ZERO |= 1<<n
  write ~(1<<n) to B, 1<<n to B+4, read r:      if bit n of r is 1: VR_ONE  |= 1<<n
for each m in VR_ZERO & VR_ONE:                 | m does not follow its own writes
  the n != m that m follows:
      after writing 1<<n (and ~ to B+4), bit m reads 1, and after ~(1<<n), bit m reads 0
  if exactly one such n, and no pair yet: VR_MISC bits 0-4 = min(n,m), 8-12 = max(n,m), bit 15 = 1
```

- A bit inverted on reads follows every n, and a short follows one: hence "exactly one".
- Registers for the pair search: `%d0` m, `%d1` n, `%d2` value then read, `%a0` B, `%a2` the n found and how many. The value written is rebuilt after each read.

### 5.4 Video RAM address lines (`vram.S`, `vram_lines`)

This uses byte accesses at B and B+2^k, for k = 0 to 15, with p = `0xAA` and its opposite q = `0x55`. G = ~(VR_ZERO | VR_ONE) is the set of good data bits. A byte at address a is compared on its lane only: `mask(a) = (G >> (24 - 8 * (a & 3))) & 0xFF`. For k ≥ 2 the lane is 0, for k = 0 it is 1, and for k = 1 it is 2.

```
for k: write p at B+2^k
write q at B
for k: if (read(B+2^k) ^ p) & mask: VR_ADDR |= 1<<k       | B+2^k is B: line k stuck low or open
write p at B
for j:
  write q at B+2^j
  if (read(B) ^ p) & mask: VR_ADDR |= 1<<j               | B is B+2^j: line j stuck high
  write p at B+2^j
if VR_ADDR bits 0-15 are 0:                              | a stuck line makes every read look like a pair
  for j: write q at B+2^j
         for k != j, if no pair yet: if (read(B+2^k) ^ p) & mask: pair (j,k) in VR_ADDR bits 16-23, bit 31
         write p at B+2^j
```

- Comparing on the good bits only keeps a stuck data bit from showing as 16 bad address lines.
- G is never kept in an address register: the masking is done as `or.l VR_ZERO,x; eor.l VR_ZERO,x`, and the same with `VR_ONE`, which clears the bad bits of x. The lane is chosen by branching on k.

### 5.5 Video RAM cells (`vram.S`, `vram_cells`)

This runs only when every data and address line passed. Otherwise the cells would only echo the line fault, and the report says they were not tested. It starts by writing 0 to USP and MSP.

```
for i in 0..16383 (long at B + 4i):
  for pattern index t in 0..3, P = 00000000, FFFFFFFF, 55555555, AAAAAAAA:
    write P at B+4i, ~P at B+(4i ^ 4); read r
    if r != P:
      count += 1                                          | VR_MISC bits 16-31
      if count <= 3: record (i, t) and r in cell slot count
      next i                                              | a cell counts once
```

- Registers: `%d0` t, `%d1` P, `%d2` read then ~P, `%a0` the cell, `%a2` its neighbour. The record goes into its slot through `%d0`, once t is no longer needed.
- The patterns sweep down the screen, the sign of life of SPEC.md step 3.
- 16 384 cells, 4 patterns, about 40 cycles each: about 0.2 s.

## 6. Report

`report` (`report.S`, level 0) draws in this order:

1. `clear`, `frame`, and the title `SE/30 DIAG 0.1` on row 1.
2. The summary, on row 40.
3. `CPU and ROM` on row 3.
4. `ROM checksum` on row 4.
5. `Video RAM` on row 5, and its evidence lines from row 6.

Then it falls into `halt`.

The summary is drawn before the Video RAM evidence lines so that `%d7` can then become `LOOP`. The ROM fault is `CRC_READ` differing from the long at `$4003 FFFC`, read at the ROM's own address like the CRC. The Video RAM fault is any of `VR_ZERO`, `VR_ONE`, `VR_ADDR`, the data pair or the count being non-zero.

Column 0 is the first inside the frame. The name is at column 0, what was found at column 18, and the verdict ends at column 59.

| Line | When |
|---|---|
| `CPU and ROM       code is running                         OK` | always |
| `ROM checksum      XXXXXXXX                                OK` | CRC_READ = stored; XXXXXXXX = CRC_READ |
| `ROM checksum      XXXXXXXX, expected YYYYYYYY           FAIL` | otherwise; YYYYYYYY = stored |
| `Video RAM         64K                                     OK` | no Video RAM fault |
| `Video RAM         64K                                   FAIL` | otherwise, then the evidence lines below |

**Evidence lines**, two spaces of indent. They are grouped in the order of this table, and within a group by ascending bit or line number:

| Line | When |
|---|---|
| `  data bits N and M move together` | the data pair, N < M |
| `  data bit N reads 0 whatever is written` | N in VR_ZERO only |
| `  data bit N reads 1 whatever is written` | N in VR_ONE only |
| `  data bit N does not follow writes` | N in both, and N is neither bit of the pair |
| `  and K more data bits fail` | after 8 data bit lines, K = the rest; the pair line is not counted |
| `  address lines N and M move together` | the address pair, N < M |
| `  address line N has no effect` | N in VR_ADDR bits 0-15 |
| `  and K more address lines fail` | after 8 address line lines, K = the rest; the pair line is not counted |
| `  cells not tested: a data or address line failed` | a data or address line failed |
| `  bad cell XXXX XXXX: wrote PPPPPPPP, read RRRRRRRR` | each of the first 3 bad cells |
| `  and K more bad cells` | count > 3, K = count - 3 |

- **`LOOP`** (`%d7`): bits 0-7 hold the bit or line number, and bits 16-23 the lines drawn in the group. K is counted after the 8th line, by going on through the bits without drawing.
- **The row bound**: with a line failure, 3 test lines, then at most 10 data lines (pair, 8, "and K more"), 10 address lines and 1 "cells not tested": 24 rows. With no line failure, 3 + 4 = 7. Rows 3 to 38 give 36.
- N, M and K are decimal. Addresses and values are hex.

**Summary** (row 40):

| Line | When |
|---|---|
| `No fault. Nothing more is tested in this version.` | no fault |
| `1 fault. Nothing more is tested in this version.` | ROM fault only |
| `1 fault. The report stops here: later tests need video RAM.` | Video RAM fault only |
| `2 faults. The report stops here: later tests need video RAM.` | both |

Every line was checked at 60 columns or fewer.

## 7. Proved Before Used

| Test | Uses | Proved by |
|---|---|---|
| Start | CPU, clock, reset, ROM select, the CPU-ROM bus | nothing: if it fails, nothing shows (SPEC.md, step 1) |
| ROM checksum | the ROM's whole contents, read as data | step 1, for the bytes of the code only. A bad byte elsewhere is what this step reports |
| Video RAM data lines | writes and reads at B, and B+4 for the opposite value | nothing, with one dependency: B+4 needs address line 2. If line 2 is open or stuck, B+4 is B, every bit fails both ways, and the report shows 32 data bits that do not follow writes instead of the address line. Accepted: the evidence is wrong but the verdict is right |
| Video RAM address lines | B and B+2^k, compared on the good data bits | the data lines, just before |
| Video RAM cells | every cell | the lines, proved just before |
| Report | video RAM writes | step 3. If it failed, the report draws "as well as the fault lets it show" (SPEC.md, step 3) |

No step touches VIA1, VIA2, main RAM or any chip register. The only writes are to video RAM, so rule 4 holds.

## 8. Build

```make
make            # build/macse30diag.rom
make test       # make, build/roms/, then tools/bench.py on tests/cases/*.case
make run        # make, build/roms/, then MAME in a window
make clean
```

- **Image**:
  - `m68k-elf-gcc -m68030 -c` on each `.S`, with `build/font.S` and `build/crc_table.S` made first.
  - `m68k-elf-ld -T src/rom.ld`, then `m68k-elf-objcopy -O binary --gap-fill 0xFF --pad-to 0x40040000`.
  - Then `tools/crc.py stamp`.
- **Linker script**: one region, `ROM (rx) : ORIGIN = 0x40000000, LENGTH = 256K - 4`. `.vectors` at 0, `.text` from `$400`, `.rodata` after it. The link fails if the code reaches the CRC.
- **ROM set** in `build/roms/macse30/`:
  - `97221136.rom` is a copy of the image.
  - `se30vrom.uk6` is 8192 zero bytes made by the Makefile, or a copy of `$(VROM)` when that variable names a file. That is HELLO.md's fallback, never committed.
- **`make run`**: `mame macse30 -rompath build/roms -window -skip_gameinfo -noreadconfig $(MAMEFLAGS)`, with its own `-cfg_directory`, `-nvram_directory` and `-snapshot_directory` under `build/run/`. MAME shows its red warning box for the checksums: press a key. `MAMEFLAGS="-str 3"` makes it end by itself, for the fence.
- `make simm` comes in M7.

## 9. Tests

**A case** is a file `tests/cases/NAME.case`:

```
fault: vram_stuck(5, 0)
---
<42 lines: the expected screen, frame included>
```

- **The `fault:` lines**: zero or more of them, each a call to a function of `tests/bench.lua`.
- **Placeholders** in the expected screen, 8 characters each like the 8 hex digits that replace them, so the columns stay true:
  - `{STORED}` is the CRC stored in the image.
  - `{CRC_RD}` is the CRC of the image with the case's `rom_flip` applied, computed by `bench.py` with `zlib.crc32`.

**`tools/bench.py`**: for each case, in parallel, it does the following.

1. It writes `build/cases/NAME/case.lua`:

   ```lua
   dofile("<abs>/tests/bench.lua")
   bench.start{ out = "<abs>/build/cases/NAME/screen.png", seconds = SECONDS,
                faults = function() vram_stuck(5, 0) end }
   ```

2. It executes MAME:

   ```
   mame macse30 -rompath build/roms -video none -sound none -nothrottle -skip_gameinfo
        -noreadconfig -nonvram_save -snapview native -nosnapbilinear -str 60
        -cfg_directory D -nvram_directory D -snapshot_directory D
        -autoboot_script D/case.lua
   ```

   Here `D` is `build/cases/NAME`, so cases in parallel share no file. `-str 60` ends an execution whose script failed. It also keeps the warning box away.
3. `tools/screen.py` turns the PNG into 42 lines: each 8×8 cell from pixel (8c, 3+8r) is matched exactly against the glyphs, and `?` is written if none matches.
4. It compares those lines with the expected screen and prints a diff on a mismatch. It exits non-zero if any case fails.

**`tests/bench.lua`** defines `bench.start` and the fault functions.

- **The space**: `manager.machine.devices[":maincpu"].spaces["program"]`.
- **The screen**: `manager.machine.screens[":screen"]`.
- **The raw video RAM**: `manager.machine.memory.shares[":vram"]`.

`bench.start`:

- calls `faults()`, which installs the taps. The script runs at time 0 after reset, before the CRC reads.
- keeps every tap and the frame subscription in a global table, so that Lua's collector never stops them;
- counts video frames with `emu.add_machine_frame_notifier` up to `seconds` of emulated time;
- then calls `screen:snapshot(out)` and `manager.machine:exit()`.

`SECONDS` is 3 to start with. Phase 4 measures the steps and sets it to twice their time.

**Faults**. Each fault is a read tap returning changed data. Write taps are never used, so MAME's picture stays clean. All the video RAM data faults of a case share one tap on `$FE00 0000`-`$FE00 FFFF`, which applies them in the order called.

| Function | Tap range | Change |
|---|---|---|
| `rom_flip(off, bit)` | the long at `$4000 0000 + (off & ~3)` | xor bit `8*(3 - (off & 3)) + bit` |
| `vram_stuck(bit, v)` | video RAM | data bit forced to v |
| `vram_invert(bit)` | video RAM | data bit inverted |
| `vram_follow(m, n)` | video RAM | data bit m := data bit n |
| `vram_alias(lines)` | video RAM | address bits listed cleared, and the long read from the share at that address |
| `vram_cell(addr, xor)` | video RAM | at that long only, data xor `xor` |

**The cases**:

| Case | Faults | Lines that differ from clean |
|---|---|---|
| `clean` | none | — |
| `rom-bit` | `rom_flip(0x3FF00, 0)` | `ROM checksum {CRC_RD}, expected {STORED} FAIL`; summary "1 fault. Nothing more…" |
| `vram-stuck-0` | `vram_stuck(5, 0)` | FAIL; `data bit 5 reads 0 whatever is written`; cells not tested; "1 fault. The report stops…" |
| `vram-stuck-1` | `vram_stuck(30, 1)` | the same, `data bit 30 reads 1 whatever is written` |
| `vram-invert` | `vram_invert(12)` | `data bit 12 does not follow writes`; cells not tested |
| `vram-short` | `vram_follow(9, 3)` | `data bits 3 and 9 move together`; cells not tested |
| `vram-short-low` | `vram_follow(3, 9)` | `data bits 3 and 9 move together`, and no "does not follow" line; cells not tested |
| `vram-many-bits` | `vram_stuck` on bits 0 to 9, value 0 | 8 lines for bits 0 to 7, `and 2 more data bits fail`; cells not tested |
| `vram-alias` | `vram_alias({9})` | `address line 9 has no effect`; cells not tested |
| `vram-many-lines` | `vram_alias({2,3,4,5,6,7,8,9,10,11})` | 8 lines for lines 2 to 9, `and 2 more address lines fail`; cells not tested |
| `vram-cell` | `vram_cell(0xFE007C10, 0x80)` | `bad cell FE00 7C10: wrote 00000000, read 00000080` |
| `vram-cells` | `vram_cell` on `FE00 0104`, `FE00 4404`, `FE00 9000`, `FE00 A000`, `FE00 FFFC`, xor 1 | 3 bad cell lines, `and 2 more bad cells` |
| `rom-and-vram` | `rom_flip(0x3FF00, 0)` and `vram_stuck(5, 0)` | both FAILs; "2 faults. The report stops…" |

- The bad cells avoid B, B+4 and every B+2^k, which the line tests use.
- `vram-cells` puts two bad cells in the picture, so its reads are faulty while MAME's picture stays clean.
- The full expected screens are in the plan, built from the lines of section 6.

**Not injected, and why**:

- `address lines N and M move together`: a true short changes where writes go too, and a tap changes data, not addresses.
- Address lines 0 and 1: they select byte lanes, and an alias between lanes needs a write tap.
- A failing address line 2 under the data line test (section 7): it needs the write side too.

The test code for these runs in every case, and its OK path is checked by `clean`.

**For the real SE/30**: nothing new. Rows 1 and 2 of the list in SPEC.md cover the facts M1 relies on. Unverified fact 4 is a schematic question, and the USP/MSP path of fact 3 is shown only by MAME.
