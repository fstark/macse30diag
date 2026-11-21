# M2 VIAs — Detailed Design

Implements the specification in [VIAS.md](VIAS.md), within the ladder and rules of [SPEC.md](../SPEC.md), and the conventions of [STYLE.md](../STYLE.md).

---

## 1. Files

```
src/
  rom.ld          + the workspace region: .bss in page 1, the stack above it
  hw.inc          + STACK_TOP, STACK_LOW
  start.S         vectors: one stub per vector; exception, bus error and interrupt handlers
  crt.S     new   c_entry; probe_read8, probe_write8, busy_loop, set_ipl, stop; text_at
  report.S        title 0.2; with no video RAM fault, the summary is left to C: bra c_entry
  diag.h    new   the C interface: section 4
  lib.c     new   memset, memcpy (GCC may call them even freestanding)
  text.c    new   strings into a buffer; the report's line, evidence line, summary
  walk.c    new   the register walk: probe, register lines, data lines
  via.c     new   the VIA table (with the VIAs' addresses), the timers, the interrupt test
  main.c    new   main: the steps after video RAM, then the summary
tools/bench.py    + {SYM name} in fault lines: a symbol's address, from build/macse30diag.elf
tests/bench.lua   + the VIA faults and rom_long (section 9)
tests/cases/      + the M2 cases; every M1 case gets title 0.2, and the VIA lines when video RAM passed
```

- **Split**: assembly keeps what needs no stack (steps 1 to 3, the handlers) and the few instructions C cannot write (`movec`, `stop`, the SR). Everything after video RAM is C.
- **One text routine**: C draws through `text_at`, a shim over the assembly `draw_text` of M1. There is one glyph routine.
- **One register walk** (`walk.c`), driven by a `struct chip`. What only a VIA needs (timers, interrupt) is in `via.c`, reached through the chip's `extra` pointer.

## 2. Hardware Used

MAME citations are tag `mame0289`. `macii.cpp` is `src/mame/apple/macii.cpp`, `6522via.cpp` is `src/devices/machine/6522via.cpp`, the CPU files are in `src/devices/cpu/m68000/`.

| What | Value | Source |
|---|---|---|
| VIA1, VIA2 | `$5000 0000`-`$5000 1FFF` and `$5000 2000`-`$5000 3FFF`, mirrored every `$0010 0000` up to `$50F0 0000` | `macii.cpp:898-899` |
| Register select | register n at base + n × `$200`: RS0-RS3 are A9-A12 | `macii.cpp:504-505`, `emumem_hedp.cpp:15`, `105` |
| Byte access | a byte read at any of the 4 lanes returns the register; a word or long write writes it 2 or 4 times. The ROM uses byte accesses only | `macii.cpp:509`, `519-522` |
| Clock | both VIAs at C7M/10 = 783.36 kHz | `macii.cpp:54-55`, `1002`, `1009` |
| Interrupts | VIA1 at level 1, VIA2 at level 2; one line at a time, SCC 4 > VIA2 > VIA1 | `macii.cpp:235-263`, `468-472`, `525-528`, `1007`, `1014` |
| Vector | autovector: 24 + level (25 for VIA1, 26 for VIA2) | `m68kcpu.cpp:2815-2820`, `m68kcommon.cpp:12-18` |
| Mask | an interrupt is taken when its level > the SR mask | `m68kcpu.h:1737` |
| Registers read back | DDRB 2, DDRA 3, T1 latches 6 and 7, ACR 11, PCR 12 read as written. IER 14 reads `IER \| 0x80` | `6522via.cpp:702-728`, `807-816` |
| IER write | bit 7 = 1 sets the bits given, bit 7 = 0 clears them | `6522via.cpp:1060-1070` |
| IFR | read as is; a write clears the bits given; a flag sets whatever IER holds; IRQ = IER & IFR ≠ 0 | `6522via.cpp:365-398`, `820`, `1073-1075` |
| Timer writes | 4 and 6: T1 latch low. 7: T1 latch high, clears IFR6. 5: T1 latch high, loads and starts T1, clears IFR6. 8: T2 latch low. 9: starts T2, clears IFR5 | `6522via.cpp:916-960` |
| Timer reads | 4: T1 low, clears IFR6. 5: T1 high. 8: T2 low, clears IFR5. 9: T2 high | `6522via.cpp:710-754` |
| Counting | from emulated time at each read; one count per VIA clock; T2 one-shot sets IFR5 at underflow, once, and counts on | `6522via.cpp:113-127`, `560-567`, `737-769` |
| Pins | ACR bit 7 drives PB7 from T1; PCR output modes drive CA2/CB2; DDR bits make port pins outputs | `6522via.cpp:617-618`, `1007-1017`, `615` |
| Shift register, VIA1 | its CB1 is the ADB modem clock: with shifting off, CB1 edges still shift it. Not used | `6522via.cpp:1199-1202`, `macii.cpp:1017` |
| Reset | ORA, ORB, DDRA, DDRB, PCR, ACR, IER, IFR = 0; timers stopped; latches kept | `6522via.cpp:329-361` |
| VIA1 port pins | PA4 overlay, PA6 screen page, PB0-2 clock chip, PB4-5 ADB state, PB6 VBL enable | `macii.cpp:437-465` |
| Unmapped read | 0, no bus error. The driver's only bus error is the SCSI one, so a VIA access never raises one in MAME | `addrmap.cpp:771`, `macii.cpp:377-380` |
| F-line | the opcode `0xFFFF` (the image's filler) raises exception 11 | `m68k_in.lst:58` |
| VBR | the vectors are fetched at VBR + 4 × vector | `m68kcpu.h:1061`, `m68kcpu.cpp:2549` |
| Exception frame | SR at 0(SP), PC at 2(SP), format and vector offset at 6(SP) | `m68kcpu.h:1218-1228` |
| F-line PC | the stacked PC is the address of the F-line opcode (`m_ppc`) | `m68kcpu.h:1621-1624` |
| Byte writes | the 68030 puts a written byte on all 4 lanes, `mem_mask` selecting one | `m68kcpu.cpp:1552-1558` |

**Unverified facts**, each with the check that settles it:

1. **The real SE/30's VIA addresses.** Apple's code is said to use `$50F0 0000`; the ROM uses `$50F0 0000` and `$50F0 2000`, which MAME mirrors. *Check*: Guide to the Macintosh Family Hardware, then M7: on the healthy board both VIA lines read OK, not NO ANSWER.
2. **A 6522 after reset** has DDRA, DDRB, ACR, PCR and IER at 0 (the register line check relies on it). *Check*: the R6522 datasheet, the reset paragraph, by page.
3. **The VIAs on the 68030 bus**: 8-bit ports on D24-D31, so that a byte access at any address reaches them (MC68030 User's Manual, dynamic bus sizing). *Check*: the manual by page, and open point 5 for the schematic.
4. **Both VIAs count the same clock** on the real board. *Check*: the schematic; M7: the two counts agree.
5. **The busy loop's speed on the real board.** It runs with the instruction cache on (5.1), so the ROM SIMM's wait states touch only its first turn; MAME's cycle counts are believed to be the cache-hit ones. *Check*: M7, the count on the VIA lines against MAME's.
6. **A VIA that does not answer** gives a bus error or a floating read (open point 4). Both are handled; MAME gives neither. *Check*: a broken board only.

## 3. Memory Layout

**The image** is M1's: vectors at `$000`, `.text` from `$400`, `.rodata`, the CRC at `$3FFFC`. The C code and its constants go in `.text` and `.rodata`. `.data` stays empty (the link fails otherwise): C has no initialised writable variable.

**The workspace**, page 1 of video RAM, from M2 on:

| Address | Size | What |
|---|---|---|
| `$FE00 0000` | up to 28K | `.bss`: every C variable and the handlers' variables, cleared by `c_entry` |
| up to `$FE00 7000` | | the link fails if `.bss` goes past it |
| `$FE00 7000`-`$FE00 7FFF` | 4K | the stack, from `STACK_TOP = $FE00 8000` down |

- Page 1 is not shown (page 2 is, `macii.cpp:439`), and step 3 proved it.
- The handlers' variables (`.bss`): `irq_count` (long), `irq_levels` (byte, bit n: level n seen), `probe_active` (byte), `probe_sp` (long).

## 4. Conventions and Interfaces

STYLE.md holds, plus what C adds:

- **C**: C11, freestanding, `-Os`. `stdint.h` types. `volatile` for every chip register. No `.data`: tables are `const`, variables start at 0.
- **Calls into assembly** follow GCC's m68k ABI: arguments on the stack, result in `%d0`, `%d0 %d1 %a0 %a1` destroyed, the rest kept.

```c
/* diag.h */
#include <stdint.h>

/* crt.S */
void text_at(int row, int col, const char *s);   /* row of the screen, column inside the frame */
int  probe_read8(const volatile uint8_t *p);     /* the byte, or -1 on a bus error */
int  probe_write8(volatile uint8_t *p, uint8_t v); /* 0, or -1 on a bus error */
void busy_loop(uint32_t n);                      /* n turns of subq/bne */
void set_ipl(int level);                         /* SR = 0x2000 | level << 8 */
void stop(void) __attribute__((noreturn));       /* bra halt */
extern volatile uint32_t irq_count;              /* interrupts taken */
extern volatile uint8_t  irq_levels;             /* bit n: one came at level n */

/* text.c */
char *put_str(char *p, const char *s);           /* each returns the end, NUL-ended */
char *put_dec(char *p, uint32_t v);
void  report_line(const char *name, const char *found, const char *verdict);
void  evidence(const char *text);                /* "  " + text, on the next row */
void  summary(int faults);                       /* row 40 */

/* walk.c */
struct result;
struct chip {                    /* defined __attribute__((aligned(4))): the case exception reads it as a long */
    void (*extra)(const struct chip *, struct result *);  /* first: the case exception taps it */
    const char *name;            /* "VIA1" */
    uint32_t base;               /* 0x50F00000 */
    uint16_t stride;             /* 0x200 */
    uint8_t  level;              /* its interrupt level */
    uint8_t  walk_reg, far_reg;  /* 6 (T1 latch low), 8 (T2 latch low, write-only) */
    struct { uint8_t reg, value; } set[3];       /* the register line check's writes */
    struct { uint8_t line, a, b; } lines[5];     /* line has no effect when a and b read alike */
    uint8_t  undo_reg, undo_value;               /* 14, 0x07: IER back to 0 */
};
enum { NO_ANSWER = 1, LINES_FAIL = 2, DATA_FAIL = 4, TIMERS_FAIL = 8, T2_STOPPED = 16, IRQ_FAIL = 32 };
struct result {
    uint8_t flags;
    uint8_t lines_bad;           /* bit n: register line RSn has no effect */
    uint8_t zero, one;           /* data bits read 0 / 1 whatever is written */
    uint8_t pair;                /* bit 7: a pair; bits 0-2 and 3-5: its bits */
    uint32_t t1, t2;             /* counts over the loop; 0 when not measured */
    uint8_t timer_why;           /* section 6, the timer lines */
    uint32_t other;              /* the other count the timer line quotes */
    uint8_t irq_why, irq_level;  /* section 6, the interrupt lines */
};
void walk(const struct chip *c, struct result *r);
int  chip_report(const struct chip *c, const struct result *r);  /* draws; 1 if a fault */

/* via.c */
extern const struct chip via1_chip, via2_chip;
void via_timers(const struct chip *a, struct result *ra, const struct chip *b, struct result *rb);
void via_interrupt(const struct chip *c, struct result *r);       /* the VIAs' extra */
```

- `report_line` and `evidence` keep the next free row in a variable, from 6 on.
- The handlers (`start.S`) use no C and keep every register but the stacked SR they change.

## 5. Routines

### 5.1 Start and the vectors (`start.S`, `crt.S`)

```
vectors: 0 SSP 0, 1 PC start, 2 buserr, 3..23 exc_N, 24 exc_24, 25..30 irq, 31..255 exc_N
exc_N:   move.w #N,%d0 ; bra exception
start .. report: as M1. report, with no video RAM fault, ends with bra c_entry instead of
         drawing the summary (CRC_READ is still in %d7 there: LOOP is used only on the fault path)
c_entry: lea STACK_TOP,%sp ; VBR = ROM_BASE ; clear .bss
         push (CRC_READ != stored) ; jsr main ; bra halt
```

- VBR goes to `ROM_BASE` so the vectors stay the image's when M3 switches the overlay off.
- Level 7 (the interrupt switch) and the spurious interrupt (24) are exceptions: they stop the ROM.

**`exception`** (`%d0.w` the vector), with no C and no trust in the stack:

```
SR = 0x2700 ; %d3 = vector
if SP in [STACK_TOP - 0x1000, STACK_TOP]: %d4 = 2(SP), the stacked PC ; flag it
row 40: 60 spaces, then "Stopped: exception " %d3, and " at " %d4 as XXXX XXXX if flagged
bra halt
```

It draws with the M1 routines (`draw_text`, `draw_dec`, `draw_addr`), which need no stack. Before the workspace there is no PC to show. In steps 1 to 3, `%a7` is CELL3 (STYLE.md), often 0 but possibly a value read from video RAM: an exception there (the interrupt switch) stacks wherever that points, and a real 68030 may double-fault and halt. Accepted: there is no register to spare.

After the probe, a bus error from a VIA (in the register lines, the timers or the interrupt test) is not caught: it shows as `Stopped: exception 2 at …`.

**`buserr`**: if SP is in the stack and `probe_active` is set, clear it, `SP = probe_sp`, return -1 from the probe (`probe_fault`). Otherwise `move.w #2,%d0 ; bra exception`. The bus error frame is dropped with the old SP: the 68030 needs no RTE for that.

**`irq`** (levels 1 to 6): save `%d0 %d1` (8 bytes: the frame's SR is then at 8(SP), its vector word at 14(SP)); level = (vector word & 0xFFF) / 4 − 24; `irq_levels |= 1 << level`; `irq_count++`; set the stacked SR's mask to 7 (`or.w #0x0700,8(%sp)`); restore; `rte`. One interrupt per window is all a test needs, and a line that stays asserted cannot hold the CPU: it returns masked.

**`probe_read8` / `probe_write8`**: `probe_sp = SP` (the caller's frame), `probe_active = 1`, one byte access, `probe_active = 0`, return the byte (or 0).

**`busy_loop(n)`**: CACR = `0x0009` (clear and enable the instruction cache), `1: subq.l #1,%d0 ; bne 1b`, CACR = `0x0008` (clear, disable). The same code every call, run from the cache after its first turn, so its time is the 68030's and not the ROM SIMM's wait states (unverified fact 5). `n` = 0 is taken as 1.

### 5.2 Main (`main.c`)

```
main(rom_fault):
  faults = rom_fault
  walk(via1) ; walk(via2)
  via_timers(via1, r1, via2, r2)
  via1.extra(via1, r1) ; via2.extra(via2, r2)          | the interrupt tests
  faults += chip_report(via1, r1) + chip_report(via2, r2)
  summary(faults) ; stop()
```

The VIA lines are drawn after both VIAs are tested: the timers compare them (VIAS.md, decisions). All of it takes about 30 ms.

### 5.3 The register walk (`walk.c`)

For a chip `c`, `R(n)` is the byte at `c.base + n × c.stride`.

**1. Does it answer.** With the probes, so a bus error is caught:

```
write R(walk)=0x28, R(far)=0x00 ; a = read R(walk)
write R(walk)=0x00, R(far)=0x28 ; b = read R(walk)
answers = some bit b in {3, 5}: bit b of a is 1 and of b is 0
any probe -1, or not answers: NO_ANSWER, stop here
```

A floating bus that holds the last value written reads `0x00` after `0x28` and fails; a constant fails.

Register 6 has RS1 and RS2 set, as every write-safe register does (6, 7, 14). With RS1 stuck low, R(6) reads T1's counter, which runs free: the chip may then read as NO ANSWER (about 9 times in 16) instead of `register line RS1 has no effect`. Accepted: the verdict is still not OK.

**2. Register lines.** Write `set[]` in order: R(6)=0x28, R(7)=0x88, R(14)=0x87 (IER: CA2, CA1, SR enabled; the CPU is masked). Read R(2), R(3), R(6), R(7), R(12), R(14). The VIA table's `lines[]`:

| Line | Fails when these read alike | Expected |
|---|---|---|
| RS0 | 6 and 7 | `0x28`, `0x88` |
| RS1 | 12 and 14 | `0x00`, `0x87` |
| RS2 | 2 and 6; 3 and 7 | `0x00` and `0x28`; `0x00` and `0x88` |
| RS3 | 6 and 14 | `0x28`, `0x87` |

Then R(14) = 0x07 (`undo`): IER back to 0. A failed line sets `lines_bad` and `LINES_FAIL`; the data lines, timers and interrupt are not tested.

- Each pair differs in 2 bits or more, so a single bad data bit cannot make two registers read alike.
- Registers 2, 3 and 12 are never written: their reset value 0 is the reference (unverified fact 2).
- Pairs of register lines that move together are not reported: a short shows as one or both lines with no effect.
- **The writes stay off the dangerous pins**: the values have bits 3, 5 and 7 only (and IER's own bits), away from the clock chip (VIA1 PB0-2), the overlay and the screen page (VIA1 PA4, PA6). Only a broken register line can send them to a port direction or control register.

**3. Data lines** (only when the register lines passed), as M1's video RAM data lines on 8 bits:

```
for n in 0..7:
  write R(walk) = 1<<n,  R(far) = ~(1<<n) ; if bit n of R(walk) is 0: zero |= 1<<n
  write R(walk) = ~(1<<n), R(far) = 1<<n  ; if bit n of R(walk) is 1: one  |= 1<<n
pair: for m in zero & one, the n != m it follows (exactly one, as M1): pair = 0x80 | min | max << 3
zero | one != 0: DATA_FAIL ; timers and interrupt not tested
```

### 5.4 Timers (`via.c`, `via_timers`)

For each VIA that answered and whose register and data lines passed, one VIA after the other, so that a VIA's count does not depend on the other's accesses:

```
R(4)=0xFF, R(5)=0xFF          | T1 one-shot from 0xFFFF; ACR is 0: PB7 untouched
R(8)=0xFF, R(9)=0xFF          | T2 from 0xFFFF
busy_loop(LOOP_N)
read T1, then T2: hi, lo, hi again; if the two hi differ, lo again and the second hi
t = 0xFFFF - value
```

`LOOP_N` is chosen in phase 3 so that `t` is about 8 000 (about 10 ms); `VIA_TICKS` is MAME's `t2` for VIA1 in the case `clean`. The checks, in order, the first that fails gives the line (section 6):

| Check | Fails when |
|---|---|
| timer 1 counts | `t1 < 16` |
| timer 2 counts | `t2 < 16` |
| the two timers agree | `\|t1 − t2\| > t2 / 64` |
| the rate | `t2 < VIA_TICKS × 3/4` or `t2 > VIA_TICKS × 5/4` |
| the two VIAs agree (both passed all the above) | `\|t2(VIA1) − t2(VIA2)\| > t2(VIA1) / 64`: both VIAs fail |

- Both counters stay far from 0 (8 000 of 65 535), so they never run out during the loop.
- Each VIA's interval is the same sequence of its own accesses around the same loop, so the two counts differ by the VIA clock's phase: a count or two, against a bound of about 120.

### 5.5 Interrupt (`via.c`, `via_interrupt`)

For a VIA that answered, whose register and data lines passed and whose timer 2 counts (the other timer checks may have failed: the interrupt does not depend on the rate), at its level L:

```
R(14)=0x7F ; R(13)=0x7F                               | IER and IFR clear
irq_count = irq_levels = 0
R(8)=0x40 ; R(9)=0x00                                 | T2 one-shot: IFR5 in about 70 counts
poll R(13) bit 5, at most 2 000 reads (≥ 2.5 ms)      | the flag, not enabled
set_ipl(0) ; busy_loop(LOOP_N / 64) ; set_ipl(7)      | about 150 µs
stuck = irq_levels & (1 << L)                         | an interrupt the VIA did not enable
R(13)=0x7F ; irq_count = irq_levels = 0
R(14)=0xA0 ; set_ipl(0)                               | T2 enabled
R(8)=0x40 ; R(9)=0x00
poll irq_levels & (1 << L), at most 2 000 turns, one read of R(13) each ; set_ipl(7)
R(14)=0x7F ; R(13)=0x7F
```

The outcomes exclude each other, taken in this order:

| Outcome | Line |
|---|---|
| `stuck` | `interrupt stuck on` |
| nothing came in the second window | `interrupt never arrives` |
| L never came, another level did (the lowest seen) | `interrupt arrives at level N, expected L` |

- Every wait is bounded: 2 000 polls, each with one VIA access (MAME aligns each on a VIA clock, `macii.cpp:474-495`), so the bound is in VIA time.
- The handler masks on its first entry: another source coming first (the SCC at level 4, which has no reset pin on a real board) ends the window, and L shows as never come. That is the third outcome.
- The handler masks on its first entry, so a stuck line costs one interrupt.
- The flag never setting in the first window shows as `interrupt never arrives` in the second.

## 6. Report

The VIA lines are drawn from row 6, each followed by its evidence lines, then the summary on row 40. Columns as M1: name at 0, found at 18, verdict ending at 59.

| Line | When |
|---|---|
| `VIA1              registers, interrupt, timer NNNN        OK` | no flag; NNNN = `t2`, decimal |
| `VIA1              registers, interrupt, timer NNNN      FAIL` | a flag, `t2` measured (`t2` ≥ 16) |
| `VIA1              registers, timers, interrupt          FAIL` | a flag, `t2` not measured or < 16 |
| `VIA1              registers, timers, interrupt     NO ANSWER` | NO_ANSWER |

`VIA2` the same. NNNN has 4 or 5 digits; with 5, the line still ends at column 59.

**Evidence lines** (two spaces of indent), in this order:

| Line | When |
|---|---|
| `  register line RSn has no effect` | n in `lines_bad`, ascending |
| `  not tested: data lines, timers, interrupt` | LINES_FAIL |
| `  data bits N and M move together` | the pair |
| `  data bit N reads 0 whatever is written` | N in zero only |
| `  data bit N reads 1 whatever is written` | N in one only |
| `  data bit N does not follow writes` | N in both, not a bit of the pair |
| `  not tested: timers, interrupt` | DATA_FAIL |
| `  timer 1 does not count` / `  timer 2 does not count` | `t1` / `t2` < 16 |
| `  timer 1 counts N, timer 2 counts M` | the two timers disagree |
| `  timer counts N per loop, expected about E` | the rate; E = VIA_TICKS |
| `  timer counts N per loop, VIA2 counts M` | the VIAs disagree (`VIA1` in VIA2's line) |
| `  not tested: interrupt` | timer 2 does not count |
| `  interrupt stuck on` | 5.5 |
| `  interrupt never arrives` | 5.5 |
| `  interrupt arrives at level N, expected L` | 5.5 |

- At most 8 data bit lines: a VIA has 8. The longest report: two VIAs with a pair and 8 bad bits each, 2 × 11 = 22 rows, rows 6 to 27. Rows 6 to 38 give 33.
- The longest line, `  timer counts 65535 per loop, expected about 65535`, has 51 columns.

**Summary** (row 40):

| Line | When |
|---|---|
| `No fault. Nothing more is tested in this version.` | no fault |
| `N fault. Nothing more is tested in this version.` | N = 1 |
| `N faults. Nothing more is tested in this version.` | N ≥ 2 |
| `Stopped: exception N at XXXX XXXX` | an exception after the workspace |
| `Stopped: exception N` | an exception before it |

The ROM checksum counts 1, each VIA with FAIL or NO ANSWER counts 1. A video RAM fault still ends the report in assembly, with M1's summary.

## 7. Proved Before Used

| Test | Uses | Proved by |
|---|---|---|
| Workspace, C | page 1 of video RAM: the stack and `.bss` | step 3 |
| Exception vectors | the image at VBR | step 2 (the checksum covers the table) |
| VIA answers | VIA reads and writes, chip select, a bus error caught | nothing: this is the first access |
| Register lines | 3 writes and 6 reads; data lines | the probe shows bits 3 and 5 follow. A bad data bit can show as a bad register line: accepted |
| Data lines | registers 6 and 8 | the register lines, just before |
| Timers | registers 4, 5, 8, 9 and the CPU loop | the register and data lines |
| Interrupt | IER, IFR, T2, the interrupt line, the CPU's mask and autovector | the timers (T2 counts), the vectors |

No test writes a port, a direction register, ACR or PCR. The overlay stays on, page 2 stays shown, the clock chip is not touched (rule 4).

## 8. Build

- **C**: `m68k-elf-gcc -m68030 -Os -std=c11 -ffreestanding -fno-builtin -fno-common -Wall -Wextra -Werror -c`.
- **Link**: `m68k-elf-ld -T src/rom.ld`, the objects, then `libgcc.a` (`$(CC) -m68030 -print-libgcc-file-name`), in case GCC calls one of its helpers.
- **`rom.ld`**: a second region `WS (rw) : ORIGIN = 0xFE000000, LENGTH = 0x7000`; `.bss (NOLOAD)` in it with `_bss_start` and `_bss_end`; the assert on `.data` stays, the one on `.bss` goes. `objcopy -O binary` writes no NOLOAD section, so the image stays 256K.
- `make`, `make test`, `make run` as M1.

## 9. Tests

**New faults** in `tests/bench.lua`. `v` is 1 or 2; the VIA's range is its 8K at `$50F0 0000` or `$50F0 2000`. A VIA's byte is on every lane of the long a tap sees, so a change is made to each of the 4 bytes.

| Function | Tap | Change |
|---|---|---|
| `via_stuck(v, bit, x)` | read, the VIA | data bit forced to x |
| `via_invert(v, bit)` | read, the VIA | data bit inverted |
| `via_follow(v, m, n)` | read, the VIA | data bit m := data bit n |
| `via_alias(v, line)` | read, the VIA | reading a register with RS`line` set returns the one with it clear (a guarded `space:read_u8`) |
| `via_silent(v, x)` | read, the VIA | every byte reads x |
| `via_silent_regs(v, regs, x)` | read, the registers listed | those read x |
| `via_high_add(v, reg, d)` | read, register 5 or 9 | the counter's high byte + d (mod 256) |
| `via_write(v, reg, from, to)` | write, one register | a write of `from` becomes `to` |
| `rom_long(addr, x)` | read, the long at addr (a multiple of 4) | reads x |

- A write tap can change a write, not drop it (`luaengine_mem.cpp:287-291`): `via_write` changes the value.
- `bench.py` replaces `{SYM name}` in a fault line by the symbol's address, from `m68k-elf-nm build/macse30diag.elf`, and applies `rom_long` as well as `rom_flip` to its copy of the image for `{CRC_RD}`: the tap is in place before step 2 reads the image.
- Reads: the changed byte is put on every lane. Writes: `via_write` compares the byte on the lane `mem_mask` selects, and returns `to` there.

**Numbers.** E1 and E2 are VIA1's and VIA2's `t2` in `clean`, measured in phase 3; `VIA_TICKS` = E1. The cases' numbers follow from them as given.

**The cases.** Rows not listed are as `clean`. Every case also has the title `SE/30 DIAG 0.2`.

| Case | Faults | Rows that differ from clean |
|---|---|---|
| `clean` | none | 6 `VIA1              registers, interrupt, timer E1        OK`, 7 the same for VIA2 with E2, 40 `No fault. Nothing more is tested in this version.` |
| `via1-stuck-0` | `via_stuck(1, 5, 0)` | 6 `VIA1 … registers, timers, interrupt FAIL`; 7 `  data bit 5 reads 0 whatever is written`; 8 `  not tested: timers, interrupt`; 9 the VIA2 line; 40 `1 fault. …` |
| `via2-stuck-1` | `via_stuck(2, 3, 1)` | 7 VIA2 FAIL; 8 `  data bit 3 reads 1 whatever is written`; 9 `  not tested: timers, interrupt` |
| `via1-invert` | `via_invert(1, 0)` | VIA1 FAIL; `  data bit 0 does not follow writes`; not tested |
| `via2-short` | `via_follow(2, 6, 2)` | VIA2 FAIL; `  data bits 2 and 6 move together`; not tested |
| `via1-rs0` | `via_alias(1, 0)` | VIA1 FAIL; `  register line RS0 has no effect`; `  not tested: data lines, timers, interrupt` |
| `via2-rs3` | `via_alias(2, 3)` | VIA2 FAIL; `  register line RS3 has no effect`; the same |
| `via2-silent` | `via_silent(2, 0)` | 7 `VIA2              registers, timers, interrupt     NO ANSWER` |
| `via2-timer-stopped` | `via_silent_regs(2, {8, 9}, 0xFF)` | VIA2 FAIL, `registers, timers, interrupt`; `  timer 2 does not count`; `  not tested: interrupt` |
| `via1-timers-differ` | `via_high_add(1, 9, -16)` | VIA1 FAIL with timer E1+4096; `  timer 1 counts E1', timer 2 counts E1+4096` (E1' = its `t1`) |
| `via2-rate` | `via_high_add(2, 5, -16)`, `via_high_add(2, 9, -16)` | VIA2 FAIL with timer E2+4096; `  timer counts E2+4096 per loop, expected about E1` |
| `via-clocks-differ` | `via_high_add(2, 5, -2)`, `via_high_add(2, 9, -2)` | VIA1 FAIL, `  timer counts E1 per loop, VIA2 counts E2+512`; VIA2 FAIL, `  timer counts E2+512 per loop, VIA1 counts E1`; `2 faults.` |
| `via1-irq-never` | `via_write(1, 14, 0xA0, 0x20)` | VIA1 FAIL; `  interrupt never arrives` |
| `via2-irq-stuck` | `via_write(2, 14, 0x7F, 0xA0)` | VIA2 FAIL; `  interrupt stuck on` |
| `exception` | `rom_long({SYM via1_chip}, 0x4003F000)` | 4 `ROM checksum      {CRC_RD}, expected {STORED}           FAIL` (the tap changes the image step 2 reads); rows 6 and 7 empty; 40 `Stopped: exception 11 at 4003 F000` |
| `many` | `rom_flip(0x3FF00, 0)`, `via_stuck(1, 5, 0)`, `via_silent(2, 0)` | ROM FAIL; VIA1 as `via1-stuck-0`; VIA2 NO ANSWER; `3 faults. …` |
| M1's cases | as M1 | title 0.2; `rom-bit` gets the two VIA lines of `clean`; the video RAM cases end as in M1 |

- In `via1-timers-differ`, only T2's high byte moves, so the two timers disagree and that is the only line. In `via2-rate` both move, so they agree, and the rate fails. In `via-clocks-differ` the shift (512, 6.5%) is inside ±25% and above 1/64: only the comparison fails.
- `via2-irq-stuck`: the clear of IER (0x7F) becomes "enable T2", so the flag of the first window raises the interrupt. The handler masks it on its first entry.
- `exception`: `via1_chip.extra` is the first long of the table, so the call jumps into the filler at `$4003 F000`, where `0xFFFF` is an F-line opcode.

**Not injected, and why**:

- A bus error on a VIA access: MAME raises none there, and Lua cannot raise one (section 2). The path is shared with the `exception` case up to `buserr`.
- `interrupt arrives at level N, expected L`: the level comes from the driver, which a tap cannot change.
- An interrupt line held low by the board, rather than enabled by the VIA: Lua cannot drive a CPU input. `via2-irq-stuck` shows the same line.
- An exception before the workspace: no tap can make steps 1 to 3 fault without changing their code.

**For the real SE/30**, rows M2 adds to SPEC.md:

| What | Look at | What each outcome means |
|---|---|---|
| The VIAs' addresses (unverified fact 1) | Both VIA lines. | NO ANSWER on the healthy board: the address is wrong. |
| The busy loop's speed against MAME's (unverified fact 5) | The count on each VIA line, against MAME's E1. | Inside ±25%: nothing to do. Outside: set `VIA_TICKS` to the board's count, and the bound stays. |
| Both VIAs on one clock (unverified fact 4) | The two counts. | Equal within 1/64: as designed. Not: the comparison is wrong for this board; drop it. |
| The interrupt levels 1 and 2, and autovectors | The interrupt part of each VIA line, and the summary. | OK: as MAME. `arrives at level N`: the glue's levels differ from MAME's. `Stopped: exception N` during the VIAs: the glue does not autovector. |
| The SCC after power on | Any `arrives at level 4`. | The SCC, which has no reset pin, asks for an interrupt at power on: M4 must quiet it before the VIA interrupt tests. |
| The 6522 reset values (unverified fact 2) | No `register line` line on the healthy board. | One: a register thought 0 at reset is not. |
