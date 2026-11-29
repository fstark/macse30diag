# M7 Real SE/30, fixes from the first runs — Detailed Design

Implements the specification in [REAL.md](REAL.md).

---

## 1. Files

```
Makefile              CROSS and NM found by themselves; -include local.mk;
                      make probe retired
.gitignore            altrom/, local.mk
tools/font.py         glyphs of 10 rows (5.1)
tools/screen.py       cells of 8x10, 34 rows, the picture's top line 1
tools/bench.py        NM found as the Makefile does; 34 rows
tests/bench.lua       press_at(t), via_force_first(v, reg, bit, x, n)
tests/cases/*.case    every expected screen: 34 rows, verdict first (6.1);
                      new: adb-held, ram-bit-cells, pattern-back, pattern-4;
                      gone: sound-irq, sound-stopped; changed: scc-clock
docs/m7-real/relayout.py   the one-off conversion of the expected screens
src/hw.inc            ROWSTRIDE 640, TEXT0
src/text.S            draw_char of 10 lines; frame of 34 rows; column
src/crt.S             text_at's row x 640; c_entry passes the CRC read;
                      screen_frame() for C; nmi
src/start.S           vector 31 to nmi; the crash's summary row
src/report.S          rows 3-5 verdict first; the summary row; title 0.7
                      and the button's hint; s_title global
src/diag.h            rows; columns; V_CAME; patterns; c_main's argument
src/text.c            report_row and evidence at the new columns; the
                      zone's and the summary's last text kept
src/keep.c            ~ for came and went
src/main.c            the poll point; redraw_all()
src/patterns.c        new: the five patterns and the wait for a press
src/cells.c           every bit tested, counted per SIMM; a poll point per
                      sweep; 56 columns
src/ram.c             the count form of a data-bit line past 56 columns
src/adb.c             a held reply collected at the start
src/sound.c           the tone timed by VIA1's timer 2; no rate, no interrupt
src/rtc.c             the date line
src/probe.c           gone (make probe retired: docs/probe/PROBE.md, git d9364ef)
```

`patterns.c` is new because the patterns touch nothing of the tests: drawing and a wait for the user.

## 2. Hardware Used

| What | Value | Source |
|---|---|---|
| Screen | 512×342, 64 bytes a line, a 1 is black, the picture at `$FE00 8040` | SPEC.md, hardware facts (`macii.cpp:214-233`) |
| Rows of 10 lines | 34 × 10 = 340 lines: the text starts on line 1 of the picture, one line spare at the bottom | computed |
| busy_loop | 20 000 turns give 8025 counts of a VIA timer at 783.36 kHz: 10.24 ms, about 0.51 µs a turn (8058 on the board: within 0.5%) | `via.c:45-48`; probe round 1, 2026-11-29 |
| The interrupt switch | level 7, autovector 31 | unverified, 2.1 (the Guide to the Macintosh Family Hardware and the MC68030 User's Manual, pages to cite; until now only our own `start.S:20`) |
| ADB, held reply | after a Talk register 3 the controller keeps polling that device on its own, holds its reply and turns PB3 on; the next Talk is answered at once with the held reply (`2F 194 H 6D+196 01+196 00-197`) | probe round 2, 2026-11-29 |
| Sound chip FIFO | plays samples written at `$000` (channel A) and `$400` (B) in stereo (`$802` = `$02`), mode 1 (`$801`); the status `$804` reads `$00` while playing and no flag reaches VIA2 CB1 in 300 ms | probe rounds 1 and 2, 2026-11-29; `asc.cpp:21-40` |
| Sample rate | 22 254.5 Hz: 35.2 counts of VIA1's timer 2 a sample. The sound chip's clock and the VIAs' come from the same crystal, so the ratio is exact on the board | Guide p.400; SPEC.md (VIA clock C7M/10, sound clock C16M: `macii.cpp:54-55`, `930`) |
| VIA1 timer 2 | counts down from `$FFFF` once its latch is written, and on past 0; read by `via_counter`, differences mod 2^16, as every timed wait since M5 | `via.c`; STYLE.md "Waits" |

### 2.1 Unverified facts

| Fact | Check |
|---|---|
| The interrupt switch raises level 7 on the SE/30, and the 68030 takes level 7 once per change to level 7, not while it stays there; which of the programmer's switch's two buttons it is | The run: one press, one pattern. A switch that bounces gives several changes: the ROM ignores presses for 300 ms after one (5.8) |
| MAME's Lua can set the 68030's PC, SR and SP: the entries exist and are writeable (`m68kcpu.cpp:1212-1223`, `2005-2009`; `luaengine.cpp:2093-2104`), so the bench can stack a format-0 frame and enter `nmi` | The `pattern-4` case fails if `press_at` does nothing |
| Any Talk collects the held reply (probe round 2: the `2F` after it got the held reply at once, the next `3F` its own). Why PB3 was on at the start of later passes in the first run, when the ROM had ended each ADB test with `talk(0x5F)` (`adb.c:186`), is not known: the collection works whatever held the reply | The `adb-held` case shows the ROM's side; the run, the ADB line ✓ on every pass |
| The board's sound chip plays samples written at the ROM's pace (round 1: the first 1022 of each beep heard; nothing tried beyond) | The run: one beep of about a third of a second, not a click |
| The SE/30's pixels are square, so a circle drawn round is round on a well-adjusted monitor | That is what the circles show; nothing to settle |

## 3. Memory Layout

No change to the image or the workspace beyond these variables (`.bss`, page 1):

| Name | Size | What |
|---|---|---|
| `presses` | 4 | presses of the interrupt switch counted by `nmi` |
| `crc_read` | 4 | the CRC step 2 read, from `c_entry` (for redrawing row 4) |
| `zone_left`, `zone_right` | 61 + 61 | the RAM zone's last text (for redrawing it); the right one reaches 27 characters (`128.0 of 128 MB  ` and the bar) |
| `wrong` | 2 × 4 × 4 | the cell test's wrong reads per bank and SIMM (was per bank and bit: 2 × 32 × 4) |
| `bad` | 2 × 4 | the data bits seen wrong, per bank |

The patterns are drawn straight into page 2, a line at a time from a 64-byte buffer on the stack; the report is redrawn from what main.c keeps (5.9). Nothing is saved of the screen.

## 4. Conventions and Interfaces

`docs/STYLE.md` holds; what changes:

- **Columns** (`diag.h`): `COL_VERDICT 0`, `COL_NAME 2`, `COL_FOUND 20`, `COL_EVIDENCE 4`. A test line: the verdict, a space, the name (18 columns), what was found (40 columns: 20 to 59). An evidence line starts at column 4: 56 columns of text.
- **Rows** (`diag.h`): `ROW_TITLE 1`, `ROW_FIRST 6`, `ROW_LAST 28`, `ZONE_RULE 29`, `ZONE_ROW 30`, `ROW_SUMMARY 32`; `report.S` and `start.S` use 32 for the summary.
- **Verdicts**: `V_OK` ✓ `0x0E`, `V_FAIL` × `0x0F`, `V_SKIP` – `0x10`, and `V_CAME` `"~"` (ASCII, the font's own `~`).

```c
void c_main(int rom_fault, uint32_t crc_read) __attribute__((noreturn));
void screen_frame(void);        /* crt.S: page 2 cleared, the frame, the title */
extern volatile uint32_t presses;          /* crt.S, counted by nmi */
int  patterns_poll(void);        /* patterns.c: a press waiting? then the patterns; 1 if shown */
void patterns_redraw(void (*redraw)(void));  /* main.c registers redraw_all */
```

`nmi` (crt.S): when SP is in the stack (`STACK_LOW` to `STACK_TOP`), `addq.l #1,presses` and `rte`, nothing else: no register changes. Otherwise (steps 1 to 3, or the report stopped after a video RAM fault: no stack) `bra halt`: the screen stays as it is. On the board the frame's push to SP 0 may already stop the CPU (a double bus fault): the same screen. After a crash the ROM is in `halt` and nothing polls: a press changes nothing.

`screen_frame` saves `%d2 %a2 %a5 %a6` as `text_at` does, and calls `clear`, `frame`, then `draw_text` of `s_title` (made `.globl`) and of `s_hint`.

## 5. Routines

### 5.1 The font, 8×10 (`tools/font.py`)

A glyph is 10 bytes, top first. From the 8 rows of unscii-8:

```
box and bar codes (1-9, 0x11, 0x12): row0, row0..row7, row7   (lines stay joined)
every other code:                    0,    row0..row7, 0      (a blank line above and below)
```

The table is 128 × 10 bytes. `screen.py` reads the same glyphs.

### 5.2 Drawing (`text.S`, `crt.S`, `hw.inc`)

- `ROWSTRIDE` 640 (10 lines of 64 bytes); `TEXT0` = `PIC + LINE` = `$FE00 8080`.
- `draw_char`: index × 10 (`lsl #1`, then `+ lsl #2` of the same), ten `move.b` to `0..9*LINE(CUR)`.
- `column`: the row is `(CUR - TEXT0) / 640` (`divu.w`, at most 33 × 640 + 63 = 21 183), then `mulu.w #640`.
- `text_at`: `row * 640` by `mulu.w`.
- `frame_rows`: row 0 top, 1 title, 2 rule, 3 to 30 sides (`.rept 28`), 31 rule, 32 summary, 33 bottom. The RAM zone's rule (29) stays C's (`zone_frame`).

### 5.3 The report's columns (`report.S`, `text.c`)

- `report.S`, rows 3 to 5: the verdict at column 0, then the name at 2, what was found at 20. The verdict is known before the name is drawn for rows 3 and 4; for row 5 it is drawn first too (video RAM's faults are already in `VR_*`). Evidence strings start with four spaces (`s_indent`, `s_and`, `s_addr_lines`, `s_addr_line`, `s_not_tested`, `s_bad_cell`).
- `text.c`: `report_row` puts the verdict at `COL_VERDICT`, the name at `COL_NAME`, what was found at `COL_FOUND`, cut at the last column; `evidence` at `COL_EVIDENCE`.
- `keep.c` `came_and_went`: the whole line when it fits in `COLUMNS - COL_EVIDENCE` (56), else without "came and went: ". `cells.c`: the list form when it fits in 56, else `SIMM2B: 8 bits wrong 9999999+ times in the cell test` (52 at most).
- `ram.c` `bank_evidence`: a data-bit line past 56 columns (`SIMM3A: data bits 0, 1, 2, 3, 4, 5, 6 do not follow writes` is 58) takes the count form: `SIMM3A: 7 data bits do not follow writes` (and `read 0`, `read 1`, `fail` alike).

Every evidence line of the current cases fits in 56 but the sound interrupt line (57), which goes first (5.6, phase order). The review checked every printable evidence string in `src/`: with the two changes above, all fit.

### 5.4 Came and went (`keep.c`)

`draw_kept(k, force_fail)`: the verdict is `×` when `force_fail`, else `~` when `k->failed && k->failed < k->ran`, else the kept verdict. It returns 1 for `×` and `~`: both count in the summary's faults.

### 5.5 ADB (`adb.c`)

After the set-up, in place of "PB3 on: the fault":

```
n = 0
while PB3 on and n < 3:            the held reply: collected and dropped
    talk_once(0x5F, scratch, &held)    Talk register 3, address 5: no device
    n++
if PB3 on: answers = 1, why = ADB_INT_ON, out     the line stays on: as before
```

Each `talk_once` is bounded (`BYTE_WAIT` × 4 at most, 40 ms). The rest of the test is unchanged; it still ends on `talk(0x5F)`.

### 5.6 Sound (`sound.c`)

`interrupt_rate` goes, with `rate_why`, `irq_why`, `rate10` and their lines. `sound_test` keeps: no answer, data pins, address pins; then the tone, first pass only, when those passed.

The tone, stereo, about 1 kHz (11 samples at `$C0`, 11 at `$40`), at volume 3, 345 ms. With VIA1 usable, timed by its timer 2:

```
mode 0, volume $60, rate 0, control $02 (stereo), FIFO mode $80 then $00, mode 1
fill both channels with 0x3FE samples (written = 0x3FE): as probe round 1, heard on the board
gone = 0 (counts), prev = t2
until gone >= 270 270 (345 ms) or 200 000 rounds:
    read $800 (brings MAME's chip up to date, asc.cpp:309), now = t2,
    gone += (prev - now) & 0xFFFF, prev = now
    played = gone * 10 / 352                  35.2 counts a sample
    while written < played + 0x300: one sample to both channels, written++
wait 0x300 samples' time (27 000 counts, bounded the same way), mode 0, volume 0
```

The queue is kept at 0x300 samples once the first 0x3FE have run down to it. On the board the chip and VIA1 run from the same crystal, so the ROM's pace is the chip's exactly; were it off, more than about 3% slow would overflow the 1K FIFO over 7 700 samples and more than about 10% fast would run it dry.

When VIA1 cannot be used: seven rounds of 0x3FE samples to both channels, each followed by `busy_loop(90 000)` (46 ms, the time 0x3FE samples take): a tone with short gaps where the writes take longer than the samples.

Lines: `memory` ✓ and `tone played: if none was heard, check UB10, UB11, J11`; after a data fault `not tested: address lines, tone`; after an address fault `not tested: tone`.

### 5.7 The cell test (`cells.c`)

- `t.good = 0xFFFFFFFF`: every data bit, also those the quick test found bad. `bank_mb` keeps "present, address lines passed".
- Counted per SIMM, not per bit, so a bad bit costs little time: `note(bank, d)` does `bad[bank] |= d` and adds 1 (saturating) to `wrong[bank][lane]` for each of the four bytes of `d` that is not 0: about 30 instructions per wrong read, against about 800 for today's loop over 32 bits (the review's disassembly). A dead SIMM then makes its bank's parts about three times slower (a wrong read on each of the 10 reads per long), not thirty.
- The line: `SIMM3A: data bit 5 wrong N times in the cell test`, N now the reads of that SIMM that came back wrong (the same number as today for one bad bit; for several bits, today's sum over the bits). The bits are those of `bad`.
- After each sweep's `zone(...)`: `if (patterns_poll()) icache(1);` (5.8): about every half second; the cache back on, as `busy_loop` leaves CACR at `$0008` (`crt.S:74`).

### 5.8 The patterns (`patterns.c`)

```
patterns_poll():
    if presses == 0: return 0
    for k = 1 to 4:
        draw pattern k, its caption
        debounce(): busy_loop 300 ms (585 000 turns), presses = 0
        wait until presses > 0                       the user's turn: no bound
    debounce()
    redraw()                                         main.c's redraw_all
    return 1
```

The wait for a press is the user's: rule 2 (never hangs) is about the hardware, and power off ends it as a press does. Patterns write page 2 only, a line at a time: each line is built in a 64-byte buffer, then copied: drawing never reads video RAM (STYLE.md).

| k | Pattern | Caption, rows 14 and 15 (lines 141-160; on pattern 1 it cuts the grid line at y 141 under the text), centred |
|---|---|---|
| 1 | white; the edge pixels white, a frame one pixel in (x 1 and 510, y 1 and 340), squares of 28 by 28 pixels from the frame, mirrored about the centre: x 29 … 225 and 286 … 482, y 29 … 141 and 200 … 312; the pixels left in the middle make black centre bars, x 253-258 (6 pixels) and y 169-172 (4 pixels) (Fred, 2026-11-29) | `Pattern 1 of 5: grid, for size and centring` / `Press the interrupt button for the next pattern` |
| 2 | white; rings of radius 160 and 80 at the centre (256, 171), radius 40 at (48, 48), (463, 48), (48, 293), (463, 293); a cross at the centre | `Pattern 2 of 5: circles, for shape` / same |
| 3 | dots: lines alternate `$AA` and `$55` | `Pattern 3 of 5: fine dots, for focus` / same |
| 4 | white: every byte 0 | `Pattern 4 of 5: white, for brightness` / same |
| 5 | the video shift register, the 74LS166 (Fred, 2026-11-29): 8 steps of 19 lines, a 1-pixel line every 8 pixels from x 96, the step k on pixel x mod 8 = k, so on input H, G … A (the hardware facts); lines 0-151 black on white, 190-341 white on black; each step labelled with its pin, `pin 14 (H)` … `pin 2 (A)`, inverted below, from x 8 + ((k + 1) mod 8): the glyphs' blank column 7 then falls on pixel k, so a stuck pin, which cuts every letter at its pixel, never cuts the label naming it (Fred, 2026-11-29) | on white, lines 159-168 and 173-182: `Pattern 5 of 5: 74LS166, a missing step = that pin stuck` / `Press the interrupt button to go back to the tests` |

A ring on line y: the pixels x whose distance to the centre is within half a pixel of r, both sides: with `dy = y - cy`, `x - cx` from `isqrt(4r² - 4r + 1 - 4dy²) / 2` (inner edge, 0 when negative) to `isqrt(4r² + 4r + 1 - 4dy²) / 2` (outer), integers only (`isqrt` by bisection, 32 bits).

The captions are drawn with `text_at`, whose cells are white behind the letters (10 lines): they stay readable on every pattern.

### 5.9 Where a press is served, and the way back (`main.c`)

- Poll points: at the start of each pass from the second, in `c_main` before `one_pass`, and in the cell test (5.7). Never inside a pass: a test is never interrupted, and `redraw()`'s `report_begin()` cannot meet a pass's half-drawn rows (`text.c:66-70`). The wait from a press to the first pattern is at most one pass of chip tests, about 2 s; a press during pass 1 is served in the cell test after it.
- `redraw_all()`: `screen_frame()`; rows 3, 4 and 5 drawn by C as `report.S` draws them (row 4 from `crc_read` and the stored CRC at `CRC_STORED`; row 5 `64K in UC6, UC7` ✓, which C only reaches when video RAM passed); `title_pass(pass_number)`; `redraw()` (the kept results, video RAM's later lines included, and the summary: at both poll points every kept result is a whole pass's); `zone_frame()` and the zone's last text (`zone_left`, `zone_right`, kept by `zone_text`).

### 5.10 The clock chip (`rtc.c`)

A date before 1989: `date before 1989: set it; if lost again, battery BT1` in place of `date lost: battery BT1 may be flat`.

## 6. Report

### 6.1 The layout

```
╔══════════════════════════════════════════════════════════════╗
║ SE/30 DIAG 0.7  Interrupt button: screen patterns     PASS 3 ║
╟──────────────────────────────────────────────────────────────╢
║ ✓ CPU and ROM       code is running                          ║
║ ✓ ROM checksum      0074B3BE                                 ║
║ ✓ Video RAM         64K in UC6, UC7                          ║
║ ✓ VIA1 UK12         registers, interrupt, clock 783 kHz      ║
║ ✓ VIA2 UK11         registers, interrupt, clock 783 kHz      ║
║ × Main RAM          SIMM3+4: 4 x 16MB   SIMM1+2: 4 x 16MB    ║
║     SIMM1B: data bit 1 wrong 178 times in the cell test      ║
║ ✓ SCC UG12          registers, interrupt, clock 3.68 MHz     ║
║ ✓ SCSI UI12         registers, bus lines driven              ║
║ ✓ Sound UE10        memory                                   ║
║     tone played: if none was heard, check UB10, UB11, J11    ║
║ ✓ SWIM UJ11         registers, drive on J8, none on J6       ║
║ ✓ Clock chip UK4    1 Hz, seconds, 1983-11-26 12:08          ║
║     date before 1989: set it; if lost again, battery BT1     ║
║ ~ ADB UL11          controller, keyboard, mouse              ║
║     came and went: failed in 1 of 3 passes, last in pass 2   ║
║ ✓ FPU UI5           registers, arithmetic                    ║
║ ✓ Video ROM UK6     checksum 4F71FF1A                        ║
║                                                              ║
╟──────────────────────────────────────────────────────────────╢
║ RAM cells, pass 1: SIMM1A 1B 2A 2B  9.4 of 128 MB █░░░░░░░░░ ║
╟──────────────────────────────────────────────────────────────╢
║ 2 faults. The tests repeat until power off.                  ║
╚══════════════════════════════════════════════════════════════╝
```

Rows 0 to 33: the report has rows 6 to 28 (23 rows; `and more not shown` on row 28 past them). The conversion of the expected screens (`relayout.py`), row by row:

- rows 0 to 5 and 6 to 28 stay where they are; rows 29 to 36 of the old screen are blank in every case (checked: no report goes past row 28); old rows 37, 38, 39, 40, 41 become 29, 30, 31, 32, 33;
- a test's line `NAME(18) FOUND… V` (verdict in the last column) becomes `V NAME(18) FOUND…`. Each raw line keeps its own length: placeholders such as `{VCRC}` (2 shorter than what it stands for) and `{VCRC_RD}` (1 longer) make raw lines of 62 to 65 characters, so the found text is padded or trimmed of spaces to the raw inner length − 20, never to 60;
- an evidence line `  TEXT` becomes `    TEXT`, two spaces fewer at its end; a line without two spaces to spare stops the script with the case's name (none once `sound-irq` is gone);
- `V` is `~` when the test's evidence has a `came and went:` line and the test is not Main RAM with a cell fault;
- the title row: `SE/30 DIAG 0.6` becomes `SE/30 DIAG 0.7  Interrupt button: screen patterns`, `PASS n` staying at the right.

`and more not shown` now comes past 23 rows of report in place of 31. The rule (`take_row`, `text.c:83-101`) does not change; no case reaches it, before or after.

### 6.2 Lines that change

| Test | Line | When |
|---|---|---|
| Sound | `✓ Sound UE10        memory` | memory and pins passed |
| | `    tone played: if none was heard, check UB10, UB11, J11` | the tone was played (first pass); stays |
| | `× Sound UE10        memory` | a pin failed: its pin lines (unchanged), then one of the two below |
| | `    not tested: address lines, tone` | a data pin failed |
| | `    not tested: tone` | an address pin failed |
| Clock chip | `    date before 1989: set it; if lost again, battery BT1` | the date's year is before 1989 |
| Any test | `~` as its verdict | it failed in some passes, passed in others |
| Main RAM | `    SIMM2B: 8 bits wrong N times in the cell test` | the cell test, more bits than fit listed |
| | `    SIMM3A: 7 data bits do not follow writes` (also `read 0`, `read 1`, `fail`) | the quick test, more bits than fit listed |
| Title | `SE/30 DIAG 0.7  Interrupt button: screen patterns` | always |

Gone: `memory, interrupt, sample rate 22.3 kHz`, `plays no sample: check its clock, UE10 pin 14 (C16M)`, `interrupt never arrives: UE10 pin 13 to UK11 pin 19 (CB1)`, `sample rate N kHz, expected 22.3 kHz`, `not tested: interrupt, needs VIA2`, `not tested: sample rate, needs VIA1`, `not tested: interrupt, sample rate`, `date lost: battery BT1 may be flat`.

### 6.3 The patterns' captions

As 5.8: each at most 50 columns, centred on rows 14 and 15.

## 7. Proved Before Used

| Test | Uses | Proved by |
|---|---|---|
| Patterns | video RAM page 2; busy_loop; the stack (`nmi` counts only with SP in it) | step 3; the CPU (step 1); C runs only after step 3 |
| ADB's collection | VIA1's shift register and PB3, timer 2 | step 4 (`via1_usable`) |
| The tone | the sound chip's memory and pins; VIA1's timer 2 | this test's own checks; step 4 |
| The cell test, all bits | bank sizes and address lines | step 5 |

## 8. Build

- `CROSS ?=` `m68k-elf-` when `m68k-elf-gcc` is on the PATH, else `m68k-linux-gnu-`; `NM ?= $(CROSS)nm`, passed to `bench.py`.
- `-include local.mk` after them: Fred's machine sets `MAME = $(HOME)/Development/mame0289/macse30` there.
- `.gitignore`: `altrom/`, `local.mk`.
- `patterns.c` joins `CSRCS`. `make simm` as before (`build/simm/uc1.bin` to `uc4.bin`).

## 9. Tests

### 9.1 Every case

All expected screens go through `relayout.py` (6.1): 34 rows, verdict first, evidence at column 4, `~` where a test came and went, title 0.7. Its `sound` step then rewrites the sound block, from the blocks the cases hold today:

| Today | Cases | Becomes |
|---|---|---|
| `memory, interrupt, sample rate 22.3 kHz` ✓, tone line | 56 | `memory` ✓, tone line |
| `memory, sample rate 22.3 kHz` ✓, `not tested: interrupt, needs VIA2`, tone line | 5 | `memory` ✓, tone line |
| `memory, interrupt` ✓, `not tested: sample rate, needs VIA1`, tone line | 4 | `memory` ✓, tone line |
| `memory` ✓, both `not tested` lines, tone line (`many`) | 1 | `memory` ✓, tone line |
| `memory, interrupt, sample rate` ×, `UE10 pin 2 (A5) has no effect`, `not tested: interrupt, sample rate` (`sound-a5`) | 1 | `memory` ×, the pin line, `not tested: tone` |
| `memory, interrupt, sample rate` ×, `UE10 pin 17 (D29): reads 0 whatever is written`, `not tested: address lines, interrupt, sample rate` (`sound-d29`) | 1 | `memory` ×, the pin line, `not tested: address lines, tone` |
| `no answer` × (`sound-silent`) | 1 | unchanged |

The rows below a removed line move up one. `rtc-battery`'s date line by hand.

### 9.2 Changed and gone

| Case | Change |
|---|---|
| `scc-clock` | fault `scc_write(0, 0x1C, 0x65)`: time constant `$65AE` = 26 030, the clock 3.6864 × 7344 / 26 032 = 1.0400 MHz, shown rounded (`put_mhz`, `scc.c:279-288`): `clock 1.04 MHz` and `clock 1.04 MHz, expected 3.67 MHz`, 0.48% from either edge of the digit (the old fault was 0.03% from one). A tick every 7 ms, inside `tick`'s 2000 polls of about 10 µs (`scc.c:101-120`) |
| `sound-irq` | gone: the interrupt is no longer checked |
| `sound-stopped` | gone: the status is no longer read |

### 9.3 New

**`adb-held`**: `fault: in_code({SYM adb_test}, {SYM adb_report}, function() via_force_first(1, 0, 3, 0, 2) end)`: the first two reads of VIA1's port B inside `adb_test` (the set-up's `|= 0x30`, then the check) have PB3 on, as with a held reply; the reads after them, and those of `talk_once`, are the controller's. Expected: the no-fault screen (ADB `✓ … controller, keyboard, mouse`). `via_force_first(v, reg, bit, x, n)` forces the bit on the first n reads of the register that its window lets through. `adb_test` and `adb_report` are next to each other in `adb.c` (checked with `nm` in the phase). So that the case can fail, it is run before the fix and must then show `interrupt to VIA1 PB3 stays on`.

**`ram-bit-cells`**: `passes: 2`, `fault: ram_stuck(0x00000000, 0x000FFFFF, 5, 1)` (an end with its low bits set, as every case: MAME refuses one with them clear, `emumem.cpp:690-691`): SIMM3A's data bit 5 (D5) reads 1 in the first MB. The quick test: `× Main RAM … ` with `    SIMM3A: data bit 5 reads 1 whatever is written`. The cell test, which now tests that bit, in the slice after pass 1: part 1 is bank A's first MB; March C- reads it 10 times a long (5 checking sweeps × 2 backgrounds), of which the bit is expected 0 in 6 (both backgrounds hold 0 in bit 5 at `p`, checked 3 times each): 6 × 262 144 = 1 572 864, `    SIMM3A: data bit 5 wrong 1572864 times in the cell test`. The RAM zone as `cell-a`'s. Its time: 1 572 864 wrong reads at about 30 instructions more each, a few seconds more on that part: pass 2 ends near 30 s, inside the bench's 66 (`bench.py:44-45`, `160`).

**`pattern-back`**: `passes: 3`, five `press_at`: 2.0, 6.0, 7.0, 8.0, 9.0 s. The first is served at a poll point (up to a pass of chip tests later, about 2 s, then 300 ms of debounce), so the second comes 4 s after it; the others come while a pattern waits, served at once. `press_at(t)`: at emulated time t, the bench stacks a format-0 frame (SR, PC, `$007C`) below SP, sets SR to supervisor with mask 7 and PC to the long at VBR + `$7C`: the ROM's `nmi`. Expected: `passes-3`'s screen, as converted: no fault, the report as with no press.

**`pattern-4`**: `passes: 2`, four `press_at`: 2.0, 6.0, 7.0, 8.0 s. Pass 2 never ends: the bench takes the picture at its limit, 66 s, on pattern 4. Expected: 34 rows of spaces but rows 14 and 15, pattern 4's two captions centred (from pattern 5, 2026-11-29: `Pattern 4 of 5` and the next-pattern line; `pattern-back` presses a sixth time at 10.0 s; pattern 5 has no case, `screen.py` cannot read text off the rows) (`screen.py` reads them on the white screen; every other cell is blank, the space glyph). It fails if `press_at` does nothing, which `pattern-back` cannot show.

### 9.4 Pictures

MAME's pictures of the five patterns (a run with one to five presses), saved as `docs/m7-real/pattern-1.png` to `pattern-5.png`, and of the case with no fault, `docs/m7-real/clean.png`.

### 9.5 For the real SE/30

Rows added to SPEC.md:

| What | Look at | What each outcome means |
|---|---|---|
| The interrupt switch | Which of the programmer's switch's two buttons is it? Press it once (the first pattern comes within about 2 s), then again, five times, then a sixth. | Patterns 1 to 5, then the report back, the passes going on: as designed. Two patterns for one press: the switch bounces past 300 ms; lengthen it. Nothing: the switch is not level 7 on this board. The tests start again from the checksum: that was the reset button. |
| The grid | Pattern 1. | A thin white line outside the black frame on all four sides, close to the edges of the glass, the squares square: the monitor is set. A side with no white line: the picture is cut there (width, height or centring). Squares taller than wide, or the reverse: height or width. |
| The shift register's staircase | Pattern 5; read the position printed next to the 74LS166 (SPEC open point 28). | Every step has its lines, above and below: as designed, and on a healthy board the pattern cannot show more. A step empty above or solid below on this board: the labels name the wrong pin, or the pin order is not H first. |
| The tone | Listen once, at the first pass. | A beep of about a third of a second: as designed. A click only: the chip does not play at the ROM's pace; `TODO.md` item 4. |
| ADB | The ADB line over 10 passes, keyboard and mouse plugged in. | ✓ every pass: as designed. `~`: a held reply the ROM did not collect; its line says how often. `×` with `interrupt to VIA1 PB3 stays on` every pass: three collections are not enough on the real controller; `TODO.md`. |
| The 8×10 text | Read the screen at arm's length. | Readable, the frame unbroken: as designed. |
| A removed SIMM (the M7 row "Which socket of a pair is A") | Main RAM after the first slices. | `SIMMnX: missing or dead` from the quick test, then `SIMMnX: 8 bits wrong N times in the cell test`: the cell test now tests it too. |
| A press with no report | Press during the first second, or after a video RAM fault. | Nothing changes on the screen: as designed (no workspace yet, or the report stopped). |
