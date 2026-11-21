# Code conventions

Set in M1 ([HELLO_DESIGN.md](m1-hello/HELLO_DESIGN.md), section 4). M2 adds those of the C.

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
| 0 | `bra` | never: ends in `bra halt` | `report`, the tail of the main sequence |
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

- Every text routine takes `CUR`, the byte of the top line of a character cell, and leaves it after what it drew. Row r, column c of the screen is at `TEXT0 + 512 r + c`; column 0 inside the frame is screen column 2.
- **Drawing never reads video RAM**: an injected read fault cannot spoil the picture.
- The strings are ASCII. Codes 1 to 9 are the frame's box characters `═ ║ ╔ ╗ ╚ ╝ ─ ╟ ╢`, listed once in `tools/font.py`, which `tools/screen.py` also reads.

## Host scripts

- Python 3, standard library only. A virtual environment `venv/` at the repo root, ignored by git, if that ever does not do; the Makefile uses it when it exists.
- MAME Lua keeps every tap and every notifier subscription in a global table: Lua's collector stops what it removes.
