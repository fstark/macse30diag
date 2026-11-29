# Code conventions

Set in M1 ([HELLO_DESIGN.md](m1-hello/HELLO_DESIGN.md), section 4); M2 added the C ([VIAS_DESIGN.md](m2-vias/VIAS_DESIGN.md), section 4).

## Assembly

- **GNU as, Motorola syntax**: registers written with `%` (`%d0`, `%sr`), hex constants `0x2700`. `$` is not hex in GNU as for m68k outside MRI mode.
- Files are `.S`, assembled by `m68k-elf-gcc -m68030 -c`, so they go through cpp.
  - cpp is used only for `#include` and `#define` of constants and register names.
  - Macros are gas `.macro`, as `#` is cpp's.
  - A constant used as an address is a plain number, not a parenthesised expression, which gas could read as an addressing mode. Its formula goes in a comment, as for `TEXT0` in `src/hw.inc`.
- **Names**: `snake_case` labels, `UPPER_CASE` constants and register names, `1:` local labels for loops. Labels made by a macro are `.Lname\@`, so they never capture a loop's `1b`.
- **Comments** start with `|`; `;` separates statements.
- **Every register is written before it is read.** MAME zeroes them at reset, the real 68030 does not, so a missing clear passes every case and fails on the board.

## Files

- One file per ladder step (`crc.S`, `vram.S`), plus `text.S` (the drawing routines) and `report.S` (every string of the screen, and the report).
- `hw.inc`: addresses and the screen geometry, each with its source. `regs.inc`: register names and the call macros.
- Generated sources go to `build/`, from host scripts: `build/font.S` from `font/unscii-8.hex`, `build/crc_table.S` from `tools/crc.py`.

## Calls before the stack (steps 1 to 3)

There is no stack before M2: a call puts its return address in a register.

| Level | Called with | Returns with | Who |
|---|---|---|---|
| 0 | `bra` | never: ends in `bra halt`, or `bra c_entry` when video RAM passed | `report`, the tail of the main sequence |
| 1 | `CALL1 label` | `RET1` = `jmp (%a6)` | routines called from `start` or `report` |
| 2 | `CALL2 label` | `RET2` = `jmp (%a5)` | leaves called from level-1 routines |

- A leaf calls nothing. No routine is called at a level other than its own.
- `report` is level 0 and calls level-1 routines only, so a line drawn many times is a macro (`TEXT`, `COLUMN`, `DATA_BITS`, `MORE`, `BAD_CELL`), not a routine.

## Registers in steps 1 to 3

| Register | Name | Use |
|---|---|---|
| `%d0 %d1 %d2 %a0 %a2` | | scratch: any routine destroys them |
| `%a5 %a6` | | return addresses, levels 2 and 1 |
| `%a1` | `CUR` | the text cursor: every text routine takes it and returns it moved |
| `%d7` | `CRC_READ`, then `LOOP` | the CRC read; from the Video RAM line on, the evidence loops: bits 0-7 the bit or line, bits 16-23 the lines of the group |
| `%d6` | `VR_ZERO` | bit n: data bit n read 0 when written 1 |
| `%d5` | `VR_ONE` | bit n: data bit n read 1 when written 0 |
| `%d4` | `VR_ADDR` | bits 0-15: address line n has no effect. Bit 31: a pair, its lines in bits 16-19 and 20-23 |
| `%d3` | `VR_MISC` | bit 15: a data pair, its bits in 0-4 and 8-12. Bits 16-31: the number of bad cells |
| `%a3 %a4 %a7` | `CELL1..3` | the value read from bad cells 1 to 3 |
| `USP` | `CELLS12` | cells 1 and 2 in bits 0-15 and 16-31: long index (bits 0-13), pattern index (bits 14-15) |
| `MSP` | `CELLS3` | cell 3, the same way, in bits 0-15 |

- `%a7` is free because there is no stack.
- USP is reached only through an address register (`move.l %usp,%a0`); `movec` takes either kind for MSP.
- `and`, `or` and `eor` take no address register as source: masks live in data registers.

## Text

- Every text routine takes `CUR`, the byte of the top line of a character cell, and leaves it after what it drew. Row r, column c of the screen is at `TEXT0 + 640 r + c` (M7: rows of 10 lines, glyphs of 10 bytes); column 0 inside the frame is screen column 2.
- **Drawing never reads video RAM**: an injected read fault cannot spoil the picture.
- The strings are ASCII. Codes 1 to 9 are the frame's box characters `═ ║ ╔ ╗ ╚ ╝ ─ ╟ ╢`, listed once in `tools/font.py`, which `tools/screen.py` also reads.

## C (from M2)

- **Where**: everything after video RAM. `c_entry` (`src/crt.S`) puts the stack at the top of page 1 (`STACK_TOP`), points VBR at the image, clears `.bss` (page 1, from `$FE00 0000`) and calls `c_main(rom_fault)`.
- **Build**: C11, `-m68030 -Os -ffreestanding -fno-builtin -fno-common -Wall -Wextra -Werror`, linked with `libgcc.a`. C objects are `build/NAME_c.o`. `lib.c` gives `memset` and `memcpy`.
- **No `.data`**: tables are `const`, variables start at 0. The link fails otherwise.
- **`volatile`** on every chip register; byte accesses only to an 8-bit chip (a word or long write writes the register 2 or 4 times).
- **`diag.h`** is the one header: the assembly calls, the text, the register walk, the chips.
- **Calls into assembly** follow GCC's m68k ABI: arguments on the stack, the result in `%d0`; `%d0 %d1 %a0 %a1` may be destroyed, the rest is kept. Assembly that calls an M1 text routine saves `%d2 %a2 %a5 %a6` (`text_at`).
- **Text**: C draws through `text_at`; `report_line` and `evidence` take the next free row from 6 on; `summary` writes row 32 (M7).
- **The user first** (AGENTS.md): a verdict is one glyph, `V_OK` ✓, `V_FAIL` ×, `V_SKIP` – (codes 0x0E-0x10 of `tools/font.py`), or `V_CAME` `~`, in the first column, the name at column 2, what was found at 20, evidence at 4 (M7: `COL_*` in `diag.h`). A chip's line gives its position (`struct chip`'s `position`); numbers carry their unit.
- **A chip** is a `struct chip` (`walk.c` reads it), plus an `extra` function for what only it needs. The table is `aligned(4)`.
  - The walk reaches it only through its `rd` and `wr` (probed: a bus error is `no answer`); each data bit has its register and the bits it may hold (`walk_reg`, `walk_mask`); a register goes back to 0 before the walk moves on.
  - Its register lines are named as on the chip (`line_names`), and `untested` says what a line fault leaves untested.
  - `found` gives what the line shows, `more` the chip's own evidence lines.
- **Waits** are counted in reads of a chip register or in `busy_loop` turns, never unbounded. A wait timed by VIA1's timer 2 (from M5) adds up differences mod 2^16 and also has a cap on reads, so a timer that counts wrong cannot hold a test.
- **What a later test needs of a VIA** is `via1_usable(&r1)` (answered, register and data lines passed, timer 2 counts) or `via2_usable(&r2)` (`via.c`); a test that needs one says `not tested: …, needs VIA1`.
- **A memory, not a register file** (the sound chip's RAM, the FPU, the video ROM, from M5) gets its own data and address test, and its evidence names the chip's pins: `pin_evidence(pos, pin, signal, what)` writes `UE10 pin 17 (D29)` then `what`, which carries its own separator (`": reads 0 whatever is written"`, `" has no effect"`).
- **Exceptions during a probe** (from M5): `exception` (`start.S`), like `buserr`, returns −1 from the probe when `probe_active` is set and SP is in the stack. `fpu.S` relies on it for the F-line of a missing FPU: the whole FPU test is one probe, so it pushes nothing and uses only `%d0 %d1 %a0 %a1`.
- **FPU instructions** are in `fpu.S` alone, assembled with `-Wa,-m68882`.

## Host scripts

- Python 3, standard library only. A virtual environment `venv/` at the repo root, ignored by git, if that ever does not do; the Makefile uses it when it exists.
- MAME Lua keeps every tap and every notifier subscription in a global table: Lua's collector stops what it removes.
- A fault's read tap on an 8-bit chip puts the byte it returns on every lane; a write tap changes only the lane `mem_mask` selects. A write tap can change a write, not drop it.
- A tap below `$4000 0000` is put back after each change of the memory map (`bench.low_taps`); main RAM's taps pass their data until the overlay is off, so as not to change the reset vectors.
- A case may give MAME's RAM size with a line `ram: 16M`; 8M when absent. From M5: `rtc: YYYYMMDDhhmmss` (the clock chip's time, UTC; `20261121140500` when absent), `mame: OPTIONS` (more MAME options, as shell words: `mame: -fdc:1 ""`), `vrom: real` (Fred's video ROM; the case is skipped without it). `{VCRC}` and `{VCRC_RD}` are the stand-in video ROM's checksums, as `{STORED}` and `{CRC_RD}` are the image's.
- Faults on one VIA register (`via_hide`, `via_force`, `via_xor`) filter on the register: `via_stuck` and `via_invert` hit them all.
