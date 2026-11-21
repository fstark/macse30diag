# M6 Passes — Detailed Design

Implements the specification in [PASSES.md](PASSES.md).

---

## 1. Files

```
src/main.c       rewritten: the pass loop, what each test keeps, the redraw
src/keep.c       new: a test's lines captured, kept and merged as text
src/cells.c      new: the cell test, its plan, its RAM zone, its evidence
src/vcheck.S     new: video RAM's lines in later passes (no stack while a byte is out)
src/vcheck.c     new: its report
src/text.c       rows written whole, the pass's rows, the capture, title, zone row
src/crt.S        probe_call: a C function run as one probe
src/ram.c        ram_report takes the cell test's verdict
src/swim.c       swim_report, the drives asked once
src/scsi.c       the bus reset once, its finding carried into later passes
src/rtc.c        the write once
src/diag.h       the new prototypes and structs
src/report.S     title SE/30 DIAG 0.6
tools/font.py    two glyphs: the bar's full and empty cells
font/unscii-8.hex  U+2588, U+2591, copied from unscii-8
tests/bench.lua  pass windows, code windows, the stop at the end of pass N, ram_cell
tools/bench.py   the passes: line, the symbols the stop needs
tests/cases/     every case: PASS 1, the RAM zone, the new summary; the M6 cases
```

A kept result is the text a test printed, not its struct: merging lines is one routine for every test, and a merged screen only ever shows lines some pass printed (5.2).

## 2. Hardware Used

| What | Value | Source |
|---|---|---|
| Sockets and data bits | bank A: SIMM3A D0-7, SIMM3B D8-15, SIMM4A D16-23, SIMM4B D24-31; bank B: SIMM1A … SIMM2B the same. A long write or read reaches the four SIMMs of a bank at once | SPEC.md hardware facts (schematic sheet 3; Guide p.216) |
| Bank sizes | 1 MB (four 256K) to 64 MB (four 16MB): always a whole number of MB | SPEC.md, RAM size bits; M3 `ram.c` (`MB << 2c`) |
| Main RAM in MAME | one flat buffer, no wait states modelled: the cell test's speed in MAME is not the board's | SPEC.md, MAME's RAM; `macii.cpp:1028`, `1064` |
| Caches | the ROM writes CACR `$0009` (instruction cache on) or `$0008` (off), never the data cache's enable; MAME models the instruction cache only and resets CACR to 0 | `crt.S` `icache`, `busy_loop`; `m68kcpu.h:98-102`, `567`; `m68kcpu.cpp:2610` |
| Video RAM | 64K at `$FE00 0000`, 8 bits wide on the board (D24-D31), 32 in MAME; UC7 D24-D27, UC6 D28-D31, pins 5, 6, 19, 20 | SPEC.md hardware facts; `report.S` `vram_pins` |
| Workspace | `.bss` from `$FE00 0000` up, stack `$FE00 7000`-`$FE00 8000`, picture from `$FE00 8040` | `hw.inc`, `rom.ld` |
| Interrupts | the C code runs at mask 7 except inside the interrupt tests (`set_ipl`) | `via.c` `via_interrupt`, `crt.S` `set_ipl` |
| MAME, the instruction being run | `CURPC` is `m_ppc`, the current instruction's address | `m68kcpu.cpp:2006`; Lua `device.state[]` (luascript ref-devices) |

Unverified, for the real SE/30:

1. **The cell test's speed.** In MAME one MB with both patterns takes 5.65 s (emulated, measured 2026-11-21 with a prototype of 5.5), so a slice of 4 MB about 23 s. MAME models no wait states for main RAM: the board is slower by an amount only a run shows. A run measures it with a watch: M7.
2. **The data cache stays off on the board** after reset, with the ROM never setting its enable: every march read then reaches the RAM. From the MC68030 User's Manual's CACR description (its page to cite when the manual is at hand); a SIMM known bad, found by the cell test on the board, shows it.
3. **A bus error from main RAM during the cell test.** MAME gives none; a dead bank on the board could. The test runs as a probe and reports it; no tap can inject it.

## 3. Memory Layout

The image: unchanged but for the new code. The workspace, all in `.bss` (page 1), cleared by `c_entry`:

| Variable | Size | Use |
|---|---|---|
| `pass_number` | 4 | `volatile uint32_t`, global: the pass running, from 1 (the bench's write tap sees each change) |
| `pass_limit` | 4 | `volatile uint32_t`, global: the bench's stop, 0 on the board, never written by the ROM |
| kept captures | 12 × about 1000 | one per test: its line and up to 16 evidence lines, as text (5.2) |
| this pass's capture | about 1000 | the test just run |
| tallies | 12 per test | passes it ran, failed, last failed |
| cell test | about 300 | wrong reads per bank and data bit, progress |

`.bss` is 460 bytes in M5 and about 14K in M6, below the stack at `$FE00 7000` (`rom.ld` asserts it). The first bytes of `.bss`, at `$FE00 0000`, are where `vcheck` tests video RAM's lines (5.4).

## 4. Conventions and Interfaces

```c
/* text.c */
void report_begin(void);            /* the pass's rows start at ROW_FIRST again */
void report_end(void);              /* rows from the next one to ROW_LAST blanked */
void capture_begin(struct capture *c);   /* lines go into c, not on the screen */
void capture_end(void);
void report_row(int row, const char *name, const char *found, const char *verdict);
                                    /* a line at a fixed row (Video RAM's, row 5); captured as report_line */
void title_pass(uint32_t n);        /* "PASS n" ending at the last column of the title row */
void zone_frame(void);              /* the RAM zone's divider, row ZONE_RULE */
void zone_text(const char *left, const char *right);   /* row ZONE_ROW, whole */
void summary(int faults);           /* "... The tests repeat until power off.", whole row */

/* keep.c */
#define KEPT_LINES  20
struct capture {
    int8_t  row;                    /* the fixed row, or -1: the next free row */
    char    verdict;                /* V_OK, V_FAIL or V_SKIP's code; 0: nothing printed */
    uint8_t nlines;
    char    name[20], found[COLUMNS - COL_FOUND + 1];
    char    line[KEPT_LINES][COLUMNS - 1];
};
struct kept {
    struct capture c;               /* what the screen shows */
    uint32_t ran, failed, last;     /* passes it got ✓ or ×, got ×, the last × */
    uint8_t  no_answer;             /* "no answer" in some failing pass, not in the one shown */
};
int  keep(struct kept *k, const struct capture *now, int sticky);  /* 5.2; 1 if now is × */
int  draw_kept(const struct kept *k, int force_fail);              /* 1 if drawn × */

/* crt.S */
int  probe_call(void (*fn)(void *), void *arg);   /* 0, or -1: a bus error or exception in fn */

/* vcheck.S, vcheck.c */
struct vcheck_result { uint8_t zero, one; uint16_t lines_bad; };
void vcheck(struct vcheck_result *r);
int  vcheck_report(const struct vcheck_result *r);  /* row 5 and its evidence */

/* cells.c */
void cells_slice(const struct ram_result *now, void (*redraw)(void));
void cells_zone(void);              /* the zone between two slices */
int  cells_fault(void);
void cells_report(void);            /* its evidence lines, under Main RAM */

/* changed */
int  ram_report(const struct ram_result *r, int cells_fault);
void swim_test(const struct result *via1, int ask_drives, struct swim_result *r);
int  swim_report(const struct swim_result *r);       /* sets swim.c's shown result, then chip_report */
void rtc_test(const struct result *via1, int protect, struct rtc_result *r);
extern int scsi_first;              /* 1 until the bus test reached RST once */
```

`ROW_LAST` becomes 36; `ZONE_RULE` 37, `ZONE_ROW` 38, `ROW_TITLE` 1; row 39 is M1's divider, 40 the summary. `V_FULL` `"\x11"` and `V_EMPTY` `"\x12"` are the bar's cells (tools/font.py).

`vcheck` is assembly. Its checking code lies between `vcheck_body` and `vcheck_body_end`, and it reads and writes nothing there but the video RAM under test: the arguments, the saved registers and the bytes taken out are read by helpers placed after `vcheck_body_end` (5.4). It masks interrupts with `move.w #0x2700,%sr` and puts SR back.

`probe_call` saves `%d2-%d7/%a2-%a6` and calls `fn(arg)` with `probe_active` set and `probe_sp` at a return address into itself: a fault goes through `probe_fault` (SP back, -1) and lands on the restoring code. `fn` must not call a `probe_*` routine: each sets `probe_sp` and clears `probe_active` (`crt.S:88-135`).

## 5. Routines

### 5.1 The pass loop (main.c)

```
c_main(rom_fault):
    zone_frame(); cells_zone()                           | "RAM cells: start after the first pass"
    kept video RAM: ran = 1                              | its power-on test passed
    for pass_number = 1, 2, ...:
        title_pass(pass_number)
        if pass_number > 1: cells_zone()                 | "paused", or why not
        report_begin(); faults = rom_fault
        if pass_number > 1: vcheck(&vc); capture vcheck_report(&vc); keep
        faults += draw_kept(video RAM)                   | row 5, the same text as M1's when ✓
        each test of M5 in its order: run it on this pass's results,
            capture its report, keep, faults += draw_kept
        report_end(); summary(faults)
        if pass_number == pass_limit: stop()             | the bench only
        cells_slice(&rr, redraw)
```

`redraw` draws every kept result again (`report_begin`, the `draw_kept` in order with Main RAM's cell lines, `report_end`, `summary`): the cell test calls it when it found something. A row written again with the same text does not change on the screen (5.3).

The once-only actions run the first time their test gets to them:

| Action | Flag | Then |
|---|---|---|
| the tone | `toned_once` | `sound_test(..., play = !toned_once, ...)`; each later result gets `toned = 1` before its report, so the tone line stays |
| the drives | `drives_once` | `swim_test(via1, !drives_once, ...)`; each later result gets the first `drives` |
| the clock's write | `protected_once` | `rtc_test(via1, !protected_once, ...)` |
| the bus reset | `scsi_first` (scsi.c) | later passes skip driving RST; the RST finding of the first time (its bits in `bus_off` and `bus_idle_on`, and any pair with RST) is put in each later result, so a bad RST stays a steady fault |

Each flag is set once its action ran (`r->toned`, `r->drives != 0xFF`, `!r->needs`, the bus test reached RST).

### 5.2 What each test keeps (keep.c)

A test's report is drawn twice: first into a capture (`capture_begin` … `capture_end`: its line and evidence lines as text), then from what is kept. The kept capture is the latest until the test first fails, then every failing pass merged:

```
keep(k, now, sticky):
    fault = now.verdict is ×;  ran = now.verdict is ✓ or ×
    had = k.failed
    if ran: k.ran++; if fault: k.failed++, k.last = pass_number
    if !had:
        if sticky and now.verdict is –: return    | Main RAM, once the cell test found a fault
        k.c = now; return
    if !fault: return                             | the × and its lines stay
    merge:
        k.c.found = now.found                     | the latest failing pass's
        k.no_answer |= (k.c.found is "no answer") != (now.found is "no answer")
        each line of now not in k.c: inserted before k.c's first "not tested:" line
            (at the end if none; dropped past KEPT_LINES)
        each "not tested: …" line of k.c that now lacks: removed (that pass tested it)
draw_kept(k, force):
    the line (at k.c.row, or the next row), verdict × if force
    the lines; "no answer in some passes" if k.no_answer and the found shown is not "no answer"
    the "came and went" line when 0 < k.failed < k.ran (6.2)
```

So a merged screen shows only lines some pass printed. A "not tested" line stays only while every failing pass printed it. "No answer" seen in some passes only is said, not lost.

Video RAM's kept starts at `ran = 1`. Main RAM is kept with `sticky = cells_fault()` and drawn with `force = cells_fault()`, then `cells_report()`. Its capture is of `ram_report(&rr, 0)`, so its tally counts the line test only.

The tests later in a pass take this pass's results, never the kept ones (rule 1): `ram_test(&r1, &r2, ...)` as in M5.

From the second pass on, the VIAs' register-line check meets other values than at reset in DDRA (VIA1 `$10`, VIA2 `$C0`: `ram.c:159-161`), and IER rewritten by the walk's `set` (`$87`). DDRB, ACR and PCR are put back by their tests (`rtc.c`, `adb.c`; PCR is never written). Its references, registers 6 (`$28`), 7 (`$88`) and 14 (`$87`), equal none of them: no false register line (checked by the review of 2026-11-21). A change to these values must keep it so.

### 5.3 Rows written whole (text.c)

`report_line`, `report_row`, `evidence`, `zone_text` and `summary` each build the whole 60-column row in a buffer, padded with spaces, and write it with one `text_at`. A row is never blanked before it is written, so a redraw with the same text leaves the screen as it was.

`report_begin` sets the next row to `ROW_FIRST` and clears the overflow; `report_end` writes blank rows from the next row to `ROW_LAST`. While a capture is open, the lines go into it and nothing is drawn.

### 5.4 Video RAM's lines in later passes (vcheck.S)

M1's checks, at the same addresses (B = `$FE00 0000`, all low bits 0, as `vram.S:48-72`), each value taken out before and put back after:

```
vcheck(r):                       | registers saved, SR = $2700, r kept in a register
    bsr save_data                | (B), (B+4) into registers
vcheck_body:
    for n = 0..31:
        (B) = 1<<n;  (B+4) = ~(1<<n); read (B): bit n 0 -> zero |= 1<<n
        (B) = ~(1<<n); (B+4) = 1<<n;  read (B): bit n 1 -> one  |= 1<<n
    bsr restore_data
    fold zero and one over the four bytes (M1's FOLD): bit n is D24 + n; good = ~(zero | one)
    for k = 0..15:
        bsr save_pair            | the bytes (B), (B+2^k) into registers
        (B+2^k) = $AA; (B) = $55;      read (B+2^k): (x ^ $AA) & good -> line k (B+2^k is B)
        (B) = $AA;     (B+2^k) = $55;  read (B):     (x ^ $AA) & good -> line k (B is B+2^k)
        bsr restore_pair
vcheck_body_end:
    SR back; zero, one, lines into *r; registers back
save_data, restore_data, save_pair, restore_pair: after vcheck_body_end, ending in rts
```

Between `vcheck_body` and `vcheck_body_end` no instruction reads memory but the bytes under test: `bsr` only writes the stack, and the helpers' reads, with their `rts`, are outside. B + 2^15 is `$FE00 8000`, page 2 below the picture: nothing shows. M1's pair checks are left out: a short shows as `does not follow writes` on its lines.

On a board whose video RAM lines fail in a later pass, the helpers read the bytes wrong too and put them back so: the workspace is by then read wrong everywhere, and the put-back adds nothing to it.

### 5.5 The cell test (cells.c)

A RAM pass fixes only the order of its parts, from this pass's `rr` when it starts. A bank counts when it is present and its address lines passed (`lines_bad == 0`); with `A` and `B` the banks' sizes in MB (0 when not):

```
total = A + B; m = min(A, B)
part p < 2m:  bank p % 2 (A first), MB p / 2
part p >= 2m: the larger bank, MB m + (p - 2m)
```

A slice is the next four parts, or fewer at the end of the RAM pass; the next slice starts the next RAM pass. Each part takes its bank's base, size and good bits (those with no line-test fault, `~(zero | one)`) from this pass's `rr` (rule 1). If this pass's Main RAM was not tested, or the part's bank does not count in it, or the MB is past the bank's size, the slice ends there: the part waits for a later slice, and the zone stays `paused`. A RAM pass that cannot start (nothing counts) is not started.

One part, through `probe_call`, with the instruction cache on:

```
for P in $00000000, $55555555:   Q = ~P;  L = 256K longs from base + MB
    up:   w P
    up:   r P, w Q
    up:   r Q, w P
    down: r P, w Q
    down: r Q, w P
    down: r P
    after each of the 6 sweeps: the zone (6.4)
r x, expecting e:  d = (x ^ e) & good; for each bit n of d: wrong[bank][n]++ (saturating at 2^32 - 1)
```

This is March C-, run on two backgrounds. Each sweep is its own loop (the sweep routine is inlined with constant flags). A bus error ends the part: the bank's `no_answer` is set (6.3), and the part counts as done. After the part, if any count moved, `redraw()`.

`cells_zone`, at the start of each pass from the second on: `paused` with the RAM pass's progress; before any RAM pass, `RAM cells: start after the first pass`, or `RAM cells: not tested: needs Main RAM` when a slice already found nothing to test.

### 5.6 The bench's stop

The ROM reads `pass_limit` after each summary: 0 on the board, so it never stops. In MAME a read tap on `pass_limit` returns the case's `passes`; when `pass_number` equals it, the ROM goes to `stop` (halt) and the frame notifier takes the picture 0.05 s later. Every case so ends on the screen of a finished pass: the RAM zone then shows `paused` or its first texts, never a moving bar.

Cases that never finish a pass (a video RAM fault, a crash) are pictured at `seconds`, as in M5.

## 6. Report

### 6.1 The title, the summary

```
║ SE/30 DIAG 0.6                                        PASS 1 ║
║ No fault. The tests repeat until power off.                  ║
║ 3 faults. The tests repeat until power off.                  ║
```

`PASS n` ends at the last column; the title ends at column 13: up to `PASS 9999999999` fits.

### 6.2 A fault that came and went

Under the test's evidence lines, when it failed in some passes and passed in others:

```
  came and went: failed in 2 of 15 passes, last in pass 9
  failed in 2 of 3815 passes, last in pass 1203
```

The first form when it fits in 58 columns, the second otherwise. The second fits up to 7-digit numbers (57 columns), about 8 years at 25 s a pass. Main RAM's counts its line test only: a bad cell shows only when its part is tested, which is not "came and went". Video RAM's counts its power-on test as a first pass.

And, when some failing passes found no answer and the one shown did not:

```
  no answer in some passes
```

### 6.3 Main RAM and its cells

Main RAM's line is × when its kept line test or the cell test found a fault. Under it, after the line test's evidence and its "came and went" line, one line per SIMM with a wrong read, bank A then B, socket by socket:

```
  SIMM4A: data bit 5 wrong 10 times in the cell test
  SIMM1B: data bits 1, 6 wrong 20 times in the cell test
  SIMM3A: 5 data bits wrong 200 times in the cell test
  SIMM1+2: no answer during the cell test
```

The bits are the SIMM's own (as M3). The list form when it fits in 58 columns, else the count of bits. Times: the sum over the SIMM's bits; at 10 million and over, `9999999+`. The longest line, `SIMM3A: 8 data bits wrong 9999999+ times in the cell test`, is 57 columns. The rows are capped by the frame as in M3: past row 36, `and more not shown`.

### 6.4 The RAM zone

Row 37 is a divider like M1's (`╟`, `─`, `╢`), row 38 the zone, written whole:

```
║ RAM cells: start after the first pass                        ║
║ RAM cells: not tested: needs Main RAM                        ║
║ RAM cells, pass 1: SIMM3A 3B 4A 4B  0.0 of 16 MB  ░░░░░░░░░░ ║
║ RAM cells, pass 1: SIMM1A 1B 2A 2B  5.3 of 16 MB  ███░░░░░░░ ║
║ RAM cells, pass 1: paused           4.0 of 16 MB  ██░░░░░░░░ ║
║ RAM cells, pass 1: paused            8.0 of 8 MB  ██████████ ║
```

- The left part is at column 0; the right part (`D of T MB`, two spaces, the bar) ends at the last column.
- D is the MB done in this RAM pass, to 0.1 MB: a sweep is 1/12 MB, so D moves at nearly every sweep, about every half second. The bar is the same progress over 10 cells, `█` full and `░` empty.
- The bar shrinks, down to 3 cells, to keep two spaces between the parts: at pass 99999 and 128 MB, `RAM cells, pass 99999: SIMM3A 3B 4A 4B  127.9 of 128 MB  ██░`.
- `paused` stays after a RAM pass ends (`8.0 of 8 MB`, bar full) until the next slice starts the next RAM pass at `0.0 of`.
- The title's `PASS 5` counts the chip passes; the zone's `pass 2` counts the RAM passes, on its own line.

### 6.5 Video RAM in later passes

Row 5 is written again each pass, as M1 wrote it. On a fault:

```
║ Video RAM         64K in UC6, UC7                          × ║
║   UC6 pin 6 (D29): reads 0 whatever is written               ║
║   UC6 pin 5 (D28): reads 1 whatever is written               ║
║   UC7 pin 19 (D26): does not follow writes                   ║
║   address line 9 has no effect                               ║
║   came and went: failed in 1 of 3 passes, last in pass 2     ║
```

Its evidence takes the first rows of the C report, before VIA1.

## 7. Proved Before Used

| Test | Uses | Proved by |
|---|---|---|
| the pass loop | everything of M5 | M5 |
| video RAM's lines, later passes | the CPU, the ROM, video RAM | steps 1 to 3 (the power-on test passed, or there are no passes) |
| the cell test | main RAM's banks, sized and with their lines tested, VIA2's size code | step 5 of the same pass |
| the once-only actions | as in M5 | as in M5 |

## 8. Build

`SRCS` gains `src/vcheck.S`; `CSRCS` gains `src/keep.c`, `src/vcheck.c`, `src/cells.c`. `make run` now runs until MAME is closed; `MAMEFLAGS="-str 3"` still ends it.

## 9. Tests

### 9.1 The bench

`bench.py`: a case line `passes: N` (1 when absent). `case.lua` gets `passes`, `pass_addr = {SYM pass_number}`, `limit_addr = {SYM pass_limit}` and `seconds = 6 + 60 * (N - 1)`; MAME's `-str` becomes `seconds + 10`, so the fallback picture can be taken.

`bench.lua`:

- A write tap on `pass_addr` keeps `bench.pass`, the pass the ROM runs.
- A read tap on `limit_addr` returns `passes`. When it is read while `bench.pass == passes`, the stop time is kept; the picture is taken at the first frame 0.05 s after it, or at `seconds`.
- `in_pass(a, b, fn)`: the faults `fn` installs act only while `bench.pass` is between a and b. `in_code(lo, hi, fn)`: only while `CURPC` is in `[lo, hi)`. They nest. Each change function of `vram_change`, `via_change`, `chip_change` and `ram_change` is wrapped at install time with the conditions then open. The faults that install their own taps (`via_write`, `scc_write`, `adb_absent`, `swim_alias`, `rom_flip`, `rom_long`) are refused inside a window, with an error.
- `ram_cell(addr, x)`: the long at `addr` reads with the bits of `x` flipped (a `ram_change` on that long).

A video RAM fault in a later pass goes inside `in_code({SYM vcheck_body}, {SYM vcheck_body_end}, ...)`: elsewhere it would also change the stack's reads and crash the ROM, which no board fault models.

### 9.2 The earlier cases

Every case of M1 to M5 gets, by script: title `SE/30 DIAG 0.6` and `PASS 1` at the right; row 37 the divider and row 38 `RAM cells: start after the first pass`; the summary's second sentence `The tests repeat until power off.`. The video RAM cases and `rom-and-vram` get the title only (`0.6`, no PASS, no zone): C never runs. `exception` keeps its crash row.

### 9.3 The M6 cases

At the default 8 MB: bank A 4 MB at 0, bank B 4 MB at `$40 0000`, so a slice is A0, B0, A1, B1, and a RAM pass two slices. The address `$1 2340` is no address of the line test (0, 4, 2^k).

| Case | Lines | Expected, beyond the clean report |
|---|---|---|
| `passes-3` | `passes: 3` | `PASS 3`, every line ✓; zone `RAM cells, pass 1: paused            8.0 of 8 MB  ██████████` |
| `came-went-via` | `passes: 3`, `fault: in_pass(2, 2, function() via_stuck(1, 3, 0) end)` | VIA1 ×, `data bit 3 reads 0 whatever is written`, `not tested: timers, interrupt`, `came and went: failed in 1 of 3 passes, last in pass 2`; zone `… paused            4.0 of 8 MB  █████░░░░░` (the slice after pass 2 found Main RAM not tested) |
| `steady-via` | `passes: 2`, `fault: via_stuck(1, 3, 0)` | `via1-stuck-0`'s report with bit 3, no "came and went" line; zone `RAM cells: not tested: needs Main RAM` |
| `two-bits` | `passes: 3`, `in_pass(2, 2, … via_stuck(2, 1, 1))`, `in_pass(3, 3, … via_stuck(2, 6, 1))` | `via2-stuck-1`'s report (VIA2 fails in pass 3); VIA2's lines: data bits 1 and 6 read 1, `not tested: timers, interrupt`, `came and went: failed in 2 of 3 passes, last in pass 3`; zone `… 4.0 of 8 MB …` |
| `once` | `passes: 2`, `fault: in_pass(2, 2, function() scsi_force(4, 7, 0) end)` | SCSI ✓: RST is not driven in pass 2, so its line reading 0 then is not seen; the tone line there; zone `… 4.0 of 8 MB …` |
| `vram-later` | `passes: 3`, `fault: in_pass(2, 2, function() in_code({SYM vcheck_body}, {SYM vcheck_body_end}, function() vram_stuck(5, 0) end) end)` | Video RAM ×, `UC6 pin 6 (D29): reads 0 whatever is written`, `came and went: failed in 1 of 3 passes, last in pass 2`; zone `… 8.0 of 8 MB …` |
| `vram-later-line` | `passes: 2`, the same with `vram_alias({9})` | Video RAM ×, `address line 9 has no effect`, `came and went: failed in 1 of 2 passes, last in pass 2` (the power-on test passed) |
| `cell-a` | `passes: 2`, `fault: ram_cell(0x00012340, 0x00200000)` | Main RAM ×, `SIMM4A: data bit 5 wrong 10 times in the cell test`; zone `… 4.0 of 8 MB …` |
| `cell-b` | `passes: 2`, `fault: ram_cell(0x00402340, 0x00000200)` | Main RAM ×, `SIMM1B: data bit 1 wrong 10 times in the cell test` |

10 wrong reads: a flipped bit reads wrong in every read sweep, 5 per background. D21 is SIMM4A's bit 5, D9 SIMM1B's bit 1 (SPEC.md, the sockets).

Each expected report is the clean report (or the named case's) with the lines above, in full in the case files.

### 9.4 What only the real SE/30 can show

Rows for "For the real SE/30" in SPEC.md:

| What | Look at | What each outcome means |
|---|---|---|
| The passes run | Leave it on 10 minutes. | `PASS` keeps counting and every line stays ✓: as designed. A line that turns × on a healthy board: a test that does not leave its chip as it found it. |
| The cell test's speed | Time one RAM pass with a watch, at the board's RAM size. | Near MAME's 5.7 s per MB: as measured in MAME. Much slower: the march can be sped up (unrolled loops). |
| The zone moves | Watch it during a slice. | The MB count moves about every half second: as designed. |
| A bad SIMM, by hand | Tape over one SIMM contact (to try), or a SIMM known bad. | Its socket named under Main RAM within the first slice. |
