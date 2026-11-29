# macse30diag — Spec

A ROM for the Macintosh SE/30 that tests the logic board and writes what is wrong on the Mac's own screen. It goes on a programmable ROM SIMM that takes the place of the stock ROM while the board is being repaired. The Mac does not boot from it.

## Why

Leaking capacitors corrode the traces and chip pins of SE/30 boards. The symptom (no boot, stripes on the screen, no sound, no SCSI) says little about which line is broken. Diagnostics exist, but none reports on the Mac itself:

| Tool | What it does | What is missing |
|---|---|---|
| Serial Test Manager, in the stock ROM | Runs tests on commands typed over the modem port. RAM tests return a mask of the failing data bits, the other tests an error code (their detail was not checked). | Needs a second computer and a serial cable. |
| [Recon](https://recon-68k.github.io) | A PC application that drives the Serial Test Manager. Lists the failed address and data lines of the RAM. | Same needs. Source not published yet. |

## What it reports

| Level | Example | Needs | In this ROM |
|---|---|---|---|
| 1. Chip verdict | "SCSI: fail" | a pass/fail test | yes |
| 2. Signal evidence | "SCSI: data bit 7 reads 0 whatever is written" | a test that walks each bit and each register | yes: the point of the project |
| 3. Board location | "check the trace to pin N of the SCSI chip" | the board's netlist as a lookup table | no (later) |

Level 2 goes a long way towards level 3. If this ROM runs, the bus is good at the CPU and at the ROM, so a bad bit seen at one chip only is on that chip's branch of the bus or inside the chip.

## Decisions (2026-11-20)

Decided by Fred:

- A tool, not a ROM that stays in the Mac. So: no Apple code, an image free to share, and tests that may destroy the contents of RAM.
- The report is on the Mac's screen, and the screen is the only output: nothing is plugged into the Mac.
- No mapping to board locations in the first version.
- No chip-level simulator (bodgewire) in the loop: too slow to give a usable Mac, and not needed without board locations.
- Real hardware is one healthy SE/30 and a ROM-inator as the ROM SIMM, flashed as four chips. There is no broken board to test on.
- MAME is the test bench of every milestone but the last. All the runs on the real SE/30 are in the last milestone, close together, with as many flashes as it takes. A run costs two flights of stairs and a slow flash, and runs spread over weeks cost far more than the same runs in one sitting.
- Text in an 8×8 font: 64 columns and 42 rows. A taller font would leave fewer rows for evidence lines. **Changed 2026-11-29 (M7):** 8×10, 34 rows: on the real SE/30's screen the rows ran together.
- The report is in a frame of box characters, from M1. Expected reports are compared as text, so a frame added late would mean rewriting each of them.
- Everything up to and including the Video RAM result is drawn with no workspace, so a video RAM fault is reported on the screen it damages. If the part of video RAM that holds the picture does not work, nothing can be read: accepted.
- The workspace (stack, variables) is in video RAM. The ROM never uses main RAM for itself.
- Assembly up to step 3 of the ladder, C after it, both built with GCC.
- The tests repeat until power off, to catch faults that come and go. Video RAM is tested once, at power on. **Changed 2026-11-21 (M6):** its data and address lines are checked again in every pass, each byte put back; its cells stay at power on only.

## Decisions (2026-11-21, M2)

Decided by Fred ([docs/m2-vias/VIAS.md](m2-vias/VIAS.md)):

- The register walk writes only the registers that drive no pin. Port direction and control registers are only read.
- An 8-bit chip's bits and lines are named by the chip's own pins: `data bit 5` is the chip's D5, `register line RS2` its RS2.
- A chip's timers are checked against a CPU busy loop (±25%, calibrated on the real SE/30 in M7), and two chips on the same clock against each other. **Changed 2026-11-21:** the line shows the chip's clock in kHz (`clock 783 kHz`), not the count, which meant nothing to someone at the board.
- An exception nobody expected stops the ROM. **Changed 2026-11-21:** the summary row says `The ROM crashed (error N at XXXX XXXX): please report it.`, since it is the ROM's fault, not the board's. A bus error from a chip being probed is NO ANSWER.
- The title carries the version, raised once per milestone.

## Decisions (2026-11-21, M4)

Decided by Fred ([docs/m4-scc-scsi/SCC_SCSI.md](m4-scc-scsi/SCC_SCSI.md)):

- One SCSI test, the full one: the chip drives each bus line and reads it back. It never selects a device, never sends a command, and pulses the bus reset once.
- Shorts between SCSI lines are tested only on a terminated bus; the board has no terminators of its own. On a bus that is not terminated, the screen names the lines on and says what to plug in.
- No SCSI interrupt and no parity line in M4: MAME cannot raise the one and has not the other; they can be added in M7, at the board.
- The serial test stays inside the chip (its internal loopback): nothing reaches a modem or a printer. A test of the ports themselves needs a loopback plug: a later option.
- The ROM resets the serial chip first, as it has no reset line.

## Decisions (2026-11-21, M6)

Decided by Fred ([docs/m6-passes/PASSES.md](m6-passes/PASSES.md)):

- A pass of chip tests, then 4 MB of the cell test, and again until power off. Every chip is then tested every 25 s or so, whatever the RAM size. The cell test starts after the first pass (rule 5).
- The cell test is a march (March C-), run with all zeros and ones, then with alternating bits.
- It goes in 1 MB parts that alternate between SIMM3A-SIMM4B and SIMM1A-SIMM2B: every read reaches the four SIMMs of a bank at once, so a SIMM cannot be tested alone, and all eight are tested within the first 2 MB.
- A RAM zone at the bottom of the screen shows the RAM pass, the SIMMs under test (or `paused`), the MB done to 0.1 MB, and a bar. No addresses.
- A bad cell is reported under Main RAM, which turns ×: the SIMM, its data bit, how many wrong reads.
- A fault that came and went keeps its × and the evidence of every pass, merged, with a line saying how often it failed. A steady fault gets no such line. **Changed 2026-11-29 (M7):** its verdict is `~`.
- Video RAM's data and address lines are checked again in every pass (open point 12).
- First pass only, as they act outside the board: the tone, the clock's write, the SCSI bus reset, asking the floppy drives whether they are there. Each runs the first time its test gets to it.

## Decisions (2026-11-21, M5)

Decided by Fred ([docs/m5-rest/REST.md](m5-rest/REST.md)):

- The tests use the real ADB firmware: MAME runs the controller's own Apple firmware. Fred's Apple files live in `apple/`, ignored by git; `make test` needs `342s0440-b.bin` there. The video ROM in the tests is our own stand-in, with one case for Fred's real one.
- The clock chip is read, then write-protected: the one write, the "final write" Apple asks for after a read. Rule 4 now says the clock's time and settings are left alone.
- The clock line shows the date and time it holds; a date before 1989 says the battery BT1 may be flat, which is not a board fault. **Changed 2026-11-29 (M7):** `date before 1989: set it; if lost again, battery BT1`: on Fred's board the battery was fine and the date only set to 1983.
- A tone plays on the first pass, once the sound chip passed: the amplifier and the speaker can only be heard. Its line, under the sound line, names the parts to check. **Changed 2026-11-29 (M7):** the ROM times the tone itself; the chip's sample rate and interrupt are no longer checked.
- The floppy drives are asked whether they are there, through their status lines only. A missing drive, keyboard or mouse is not a fault.
- The sound chip's, the FPU's and the video ROM's evidence names their pins. The FPU line does not name the chip (MAME's answers as a 68881).

## Decisions (2026-11-21, after M3)

Decided by Fred, the user first (AGENTS.md):

- The verdict is one glyph at the end of the line: ✓ passed, × failed or no answer, – not tested, with the reason in place of what was found. **Changed 2026-11-29 (M7):** the verdict comes first, at the left, next to the test's name.
- A chip's line gives its position as the board prints it (`VIA1 UK12`); video RAM faults name the chip and pin (`UC6 pin 6 (D29)`).
- The VIA lines give the clock in kHz; a crash says the ROM crashed and asks for a report.

## Decisions (2026-11-21, M3)

Decided by Fred ([docs/m3-ram/RAM.md](m3-ram/RAM.md)):

- Step 5 sizes each bank and tests its data and address lines; its cells come with the passes (M6).
- A report that could pass the frame is capped: per bank one line per SIMM, at most 5 address lines (or 4 and `and K more`); past row 38, `and more not shown`. **From M6:** past row 36, the RAM zone taking rows 37 and 38. **From M7:** past row 28, the RAM zone taking rows 29 and 30.
- Inside a SIMM, data bits are the SIMM's own; address lines are the CPU's.
- Main RAM runs only when both VIAs' register and data lines passed; otherwise not tested (–), `needs VIA1` (or VIA2).
- The sockets are named as on the schematic, SIMM1A to SIMM4B; the board prints one label per pair.
- **On the screen, a bank is named by its labels** (2026-11-21): `SIMM3+4` (Apple's bank A) and `SIMM1+2` (bank B), with SIMM sizes as sold (`256K`, `1MB`, `4MB`, `16MB`). Nothing on the board says A or B. Which socket of a pair is `SIMMnA` is settled in M7, and its name may then change to the socket's position.
- The MAME cases run at 8 MB unless they say otherwise; one case per other size: 1, 2, 4, 5, 16 and 128 MB.

## Decisions (2026-11-29, M7)

Decided by Fred after the first runs on his SE/30 ([docs/m7-real/REAL.md](m7-real/REAL.md), [docs/probe/PROBE.md](probe/PROBE.md)):

- No more investigation rounds: a run costs about 20 minutes. What is still unknown is in `TODO.md`.
- The beep always plays, timed by the ROM; the sound line gets ✓ when the chip's memory passes. Its sample rate and interrupt: later.
- An 8×10 font, 34 rows; the frame's and the bar's characters fill the 10 lines.
- The verdict first; `~` for a test that failed in some passes and passed in others.
- The interrupt button shows five patterns, one per press: four for the monitor, then one for the video shift register (Fred, 2026-11-29); the sixth press goes back to the report, the tests going on.
- The cell test covers every data bit, also those the quick test found bad.

## Rules

1. A test uses only what earlier tests have proved.
2. It never hangs: every wait has a timeout.
3. It never goes silent: a line is drawn as soon as its test ends.
4. It is harmless to the machine: nothing is written to a SCSI drive or a floppy, and the clock chip's time and settings are left alone (it is write-protected after the reading, as Apple asks: M5).
5. Quick checks before long ones: every chip gets a verdict within seconds, the long RAM test runs in the later passes: a slice of 4 MB after each pass (M6).
6. A test keeps its evidence: it reports what it read, not only pass or fail.

## The ladder

| Step | What it proves | Workspace | If it fails |
|---|---|---|---|
| 1. Start | The code runs: CPU, clock, reset, ROM select, the bus between CPU and ROM. | registers | Nothing shows. This ROM cannot say more. |
| 2. ROM checksum | The whole ROM reads back correctly. | registers | Reported, then it goes on: later results may be wrong. |
| 3. Video RAM | The 64K of video RAM: data lines, address lines, cells. The screen flickers with the test patterns, the first sign of life. | registers | Reported on the screen, as well as the fault lets it show. The report stops here. |
| 4. VIA1, VIA2 | Registers, timers, the interrupt reaching the CPU. | video RAM | Later steps that need a VIA say so in their line. |
| 5. Main RAM | The overlay switches off. Then per bank: size, data lines, address lines, down to the SIMM. | video RAM | Reported per bank and SIMM. |
| 6. The rest | SCC, SCSI, sound, SWIM, clock chip, ADB, FPU, video ROM. | video RAM | Reported per chip. |

- After step 3 the screen is cleared on page 2. The frame, the title and the lines of steps 1 to 3 are drawn, with the Video RAM evidence lines if it failed, still with no workspace: the text routine uses registers only. Text on a screen with a few bad bits stays readable. If the CPU cannot write video RAM at all, nothing shows, as in step 1.
- If video RAM passed, the stack and variables then go in page 1.
- Steps 1 to 3 have no stack: a subroutine gets its return address in a register.
- The VIAs come before main RAM because main RAM depends on them: a VIA1 pin switches the overlay off (the ROM shown at address 0 after reset, hiding the first 256K of RAM), and VIA2 pins give the glue logic the size of bank A.
- Exception vectors are in ROM, through the 68030's vector base register. From step 4 on, a bus error on a dead chip becomes a line of the report. Steps 1 to 3 touch nothing that could fault, as there is no stack to take the exception.
- Steps 1 to 3 run once, at power on. A pass repeats steps 4 to 6. The video RAM test wipes the memory that by then holds the screen and the workspace, so it is not repeated. From M6, each pass from the second checks video RAM's data and address lines again, each byte put back at once: a line fault that comes and goes gets its line of the report. Its cells are tested at power on only.
- Between two passes, a slice of the cell test: 4 MB of main RAM, its cells written and read back (M6).

### The register walk

One routine tests every chip of steps 4 and 6, driven by a table: the chip's address, its registers that hold a written value, its interrupt. It checks:

- the data lines, by walking a bit through a register;
- the register-select lines, by writing a different value to each register and looking for two that answer as one;
- the interrupt line, by making the chip raise it;
- the chip's clock, by watching a timer count.

An open line does not read as 0. It reads as what was last on the bus, which can be the value just written. So between a write and the read that checks it, the walk puts the opposite value on the same bus lines with a write elsewhere.

## The report

512×342 pixels in an 8×10 font give 64 columns and 34 rows (M7: lines 1 to 340). The frame takes two rows, and on each side one column and one column of margin: the lines inside it have 60 columns and 32 rows. One line per test: verdict, name, what was found. Evidence lines follow, indented to column 4. The title row says the interrupt button shows the screen patterns.

```
╔══════════════════════════════════════════════════════════════╗
║ SE/30 DIAG 0.7  Interrupt button: screen patterns     PASS 5 ║
╟──────────────────────────────────────────────────────────────╢
║ ✓ CPU and ROM       code is running                          ║
║ ✓ ROM checksum      3A7F19C2                                 ║
║ ✓ Video RAM         64K in UC6, UC7                          ║
║ ✓ VIA1 UK12         registers, interrupt, clock 783 kHz      ║
║ ~ VIA2 UK11         registers, interrupt, clock 783 kHz      ║
║     came and went: failed in 1 of 5 passes, last in pass 3   ║
║ × Main RAM          SIMM3+4: 4 x 1MB   SIMM1+2: 4 x 256K     ║
║     SIMM3A: data bit 5 reads 1 whatever is written           ║
║     SIMM1+2: address line 7 has no effect                    ║
║ ✓ SCC UG12          registers, interrupt                     ║
║ × SCSI UI12         registers                                ║
║     data bit 7 reads 0 whatever is written                   ║
║ × Sound UE10        no answer                                ║
║ ✓ SWIM UJ11         registers, drives on J8 and J6           ║
║ ✓ Clock chip UK4    1 Hz, seconds, 2026-11-21 14:05          ║
║ ✓ ADB UL11          controller, keyboard, mouse              ║
║ ✓ FPU UI5           registers, arithmetic                    ║
║ ✓ Video ROM UK6     checksum 4F71FF1A                        ║
╟──────────────────────────────────────────────────────────────╢
║ RAM cells, pass 1: SIMM1A 1B 2A 2B  5.3 of 16 MB  ███░░░░░░░ ║
╟──────────────────────────────────────────────────────────────╢
║ 4 faults. The tests repeat until power off.                  ║
╚══════════════════════════════════════════════════════════════╝
```

| Verdict | Meaning |
|---|---|
| ✓ | Every check of the test passed. |
| ~ | It failed in some passes and passed in others (M7): the line under it says how often. |
| × | A check failed, evidence lines follow; or, with `no answer` in place of what was found, nothing comes back from the chip. |
| – | Not tested: a step this test needs has failed, and the line says which (`not tested: needs VIA2`). |

A chip's line names it and its position, as the board prints them (`VIA1 UK12`): letters A to L along the edge with the gold contacts, numbers 1 to 13 up the side.

| Evidence line | Points to |
|---|---|
| data bit N reads 0 (or 1) whatever is written | a line stuck, or shorted to ground (or +5 V) |
| data bit N does not follow writes | an open line |
| data bits N and M move together | a short between two lines |
| address line N has no effect | an open or stuck line: two registers or cells answer as one |
| address lines N and M move together | a short between two lines |
| interrupt never arrives, interrupt stuck on | the interrupt line, or the VIA input it goes through |
| timer does not count, seconds do not advance | the chip's clock |
| no answer | chip select, power or a dead chip: they cannot be told apart |

- A failure seen in any pass stays on the screen, with the evidence of every pass merged; when the test also passed in some pass, `~` and `came and went: failed in K of N passes, last in pass L`. `PASS n` counts the passes; the RAM zone counts its own RAM passes.
- The interrupt button (M7): each press shows the next of five patterns (a grid, circles, fine dots, white for the monitor; a staircase for the video shift register, the 74LS166), served between two tests within about 2 s; the sixth press brings the report back and the tests go on.
- No key is needed at any point: ADB may be dead.

## Hardware facts used

Read on 2026-11-20 from MAME's source (`src/mame/apple/macii.cpp`) and the RetroTech wiki. The rows M1 relies on were checked on 2026-11-21 against MAME tag `mame0289` (the version installed), with the line, and in MAME by the cases. None is checked against a board or the schematic yet.

| What | Value | Source |
|---|---|---|
| CPU | 68030 at 15.6672 MHz | MAME |
| ROM | at `$4000 0000`, stock image 256K, repeated up to `$4FFF FFFF` | `macii.cpp:895`, wiki |
| Overlay | after reset the ROM is also at address 0, read-only, and nothing but the ROM is mapped below `$4000 0000`; VIA1 port A bit 4 at 0 switches it off | `macii.cpp:297`, `442`, `574-705`, `756-757` |
| Video RAM | 64K at `$FE00 0000`: page 1 at `+$0000`, page 2 at `+$8000`. Real board: two 64K×4 chips, an 8-bit port on D24-D31 (UC7: D24-D27, UC6: D28-D31, on pins 5, 6, 19, 20); the 68030 reads a long as four bytes. MAME models it 32 bits wide | schematic redraw 050-0253-01, "Video Interface" and the data-line matrix; `macii.cpp:914`, `1169` |
| Page shown | chosen by VIA1 port A bit 6; page 2 after reset | `macii.cpp:439`, `760`, wiki |
| Picture | 512×342, 1 bit a pixel, 64 bytes a line, starts `$40` into the page, a 1 is black, the top bit of a byte on the left | `macii.cpp:214-233` |
| Reset | SSP from the long at 0, PC from the long at 4; SR with S=1 and interrupt mask 7, VBR 0, caches and MMU off | `m68kcpu.cpp:870-871`, `1158-1181`, `2610` |
| Registers after reset | MAME zeroes D0-D7, A0-A7, USP and MSP; the real 68030 leaves them undefined, so the ROM writes every register before reading it | `m68kcpu.cpp:2597-2606` |
| Unmapped read | returns 0, with no bus error, in MAME | `addrmap.cpp:771`, `emumem_heun.cpp:8-17` |
| Room left | the picture takes 21 888 bytes of page 2, so page 1 (32K) is free for the workspace | computed |
| Video shift register | one 74LS166 shifts each byte of video RAM out as 8 pixels; its input H goes out first (the leftmost pixel of each byte), then G … A. Pins, the same on the DIP and on the board's surface-mount chip (pin 14 is H on UE8: Fred, 2026-11-29): A 2, B 3, C 4, D 5, E 10, F 11, G 12, H 14, QH 13. One on the board, a bit stuck black shows a dark line every 8 pixels (Fred, photo of an SE/30 with a broken trace, 2026-11-29). On the board: UE8, printed `LS166`, a 16-pin surface-mount chip between UD8 and UF8 (Fred's photo, 2026-11-29) | TI SN74LS166A datasheet, rev. March 1988, p. 2-529; Fred's photo of his SE/30, 2026-11-29 |
| Video ROM | UK6 (341-0650, a 2764): 8K at `$FEFF E000`, a byte per address, on D24-D31 (pins 11-13, 15-19), A0-A12 on pins 10-3, 25, 24, 21, 23, 2. It ends in a declaration ROM's identification block (test pattern `$5A932BC7`, ByteLanes `$0F`) and checksum (rotate left 1, add the byte, the CRC field as 0): Fred's `se30vrom.uk6` checks as `4F71FF1A`, 2026-11-21 | `macii.cpp:916`, `1172-1173`; schematic pin matrices; Designing Cards and Drivers, 3rd ed., pp.156-160 |
| VIA1, VIA2 | `$5000 0000`, `$5000 2000`, mirrored up to `$50F0 0000`; the ROM uses `$50F0 0000` and `$50F0 2000` | `macii.cpp:898-899`, wiki |
| SCC | `$5000 4000`, mirrored to `$50F0 4000`: +0 B control, +2 A control, +4 B data, +6 A data; one register pointer for both channels; RR12/RR13 read back WR12/WR13; WR9 `0xC0` resets it; its timer clocked from RTxC (3.672 MHz on the board, 3.6864 MHz in MAME); interrupt level 4; local loopback in WR14 | `macii.cpp:900`, `944-945`; `z80scc.cpp:903-941`, `1205`, `1616-1628`, `2031-2050`, `2313-2338`; Guide Fig 10-5 p.369, Table 3-5 p.101 |
| SCSI chip | registers at `$5001 0000 + n × $10`, mirrored to `$50F1 0000`; the 53C80 drives the bus from its own pins (no buffer) and reads it back; no terminators on the logic board; IRQ to VIA2 CB2 | `macii.cpp:308-312`, `363-369`, `372-375`; `ncr5380.cpp`; NCR SP-1051 pp.8-24; schematic "SWIM & SCSI"; Guide pp.377-378, Fig 11-8 p.390 |
| Chip positions | printed on the board on a grid (A-L along the gold contacts, 1-13 up the side): VIA1 UK12, VIA2 UK11 (both marked 65C22: only the signals tell them apart), video RAM UC6 and UC7, SCC UG12, SCSI UI12, sound UE10, SWIM UJ11, clock chip UK4, ADB UL11, FPU UI5, video ROM UK6, CPU UK8, glue UI8; the ROM socket is ROMSIMM1 | schematic redraw 050-0253-01; photo of board 820-0260-10 (RetroTechWiki, 2019) |
| VIA registers | register n at base + n × `$200` (RS0-RS3 are A9-A12); a byte at any lane; DDRA, DDRB, the T1 latches, ACR, PCR read back; IER reads with bit 7 set | `macii.cpp:504-509`, `6522via.cpp:702-728`, `807-816` |
| VIA clock | both at C7M/10 = 783.36 kHz | `macii.cpp:54-55`, `1002`, `1009` |
| VIA interrupts | VIA1 level 1, VIA2 level 2, autovectored (25, 26); SCC level 4 above both | `macii.cpp:235-263`, `m68kcpu.cpp:2815-2820`, `m68kcommon.cpp:12-18` |
| VIA after reset | ports, direction registers, ACR, PCR, IER, IFR at 0; timers stopped | `6522via.cpp:329-361` |
| VIA1 pins | PA4 overlay, PA6 screen page, PB0-2 clock chip, PB4-5 ADB state, PB6 VBL enable; CA2 the clock chip's 1 Hz | `macii.cpp:437-465`, `936` |
| VBL on the SE/30 | VIA2 CA1, every second frame in MAME, only once VIA1 PB6 is driven low | `macii.cpp:806-853` |
| Bus errors | none from a VIA in MAME: the driver's only one is SCSI's | `macii.cpp:377-380` |
| Overlay | VIA1 PA4 (DDRA bit 4, ORA bit 4 low) switches it off. Real: all of `$0000 0000`-`$3FFF FFFF` is ROM while on; MAME: only the 256K at 0 | Guide p.131, Table 4-5 p.163; `macii.cpp:297`, `301`, `437-443`, `586` |
| RAM size bits | VIA2 PA6-7: the size of bank A's chips, 256K, 1M, 4M, 16Mbit; they set where the glue stops selecting bank A. MAME's bank B is flat after bank A whatever the code | Guide Tables 4-9, 4-10 pp.166-167; `macii.cpp:574-705` |
| Sockets | bank A: SIMM3A D0-7, SIMM3B D8-15, SIMM4A D16-23, SIMM4B D24-31; bank B: SIMM1A … SIMM2B the same, so a long read or write reaches the four SIMMs of a bank at once. The board prints SIMM1 to SIMM4, one label per pair (Fred's board 820-0260-10, photo of 2026-11-21) | schematic redraw 050-0253-01 sheet 3; Guide p.216 |
| Caches | the ROM only ever sets CACR to `$0009` (instruction cache on) or `$0008` (off), never the data cache's enable, so the cell test's reads reach the RAM; MAME models the instruction cache only and resets CACR to 0. The board's data cache off after reset: from the MC68030 User's Manual, page to cite | `crt.S`; `m68kcpu.h:98-102`, `567`; `m68kcpu.cpp:2610` |
| SIMMs | 30-pin, 8 bits wired; four of one size per bank or none; bank A never empty; larger SIMMs in bank A | Guide p.211; technote HW 25 |
| MAME's RAM | `-ramsize` 1M to 128M, one flat buffer, no SIMM; reads past it 0; a map change drops the Lua taps in it | `macii.cpp:1028`, `1064`, `ram.cpp:174`, `emumem_hedr.ipp:268-282` |
| SCC | `$5000 4000` | MAME, wiki |
| SCSI | registers `$5001 0000`, handshake `$5000 6000`, pseudo-DMA `$5001 2000` | MAME |
| Sound | the Apple Sound Chip, UE10, at `$5001 4000` mirrored to `$50F1 4000`: 2K of RAM at +0, registers from +`$800` (`$804` status, cleared by a read; `$806` volume). D24-D31 on pins 22-15, A0-A11 on pins 41-44, 1-4, 7-10, INT pin 13 to VIA2 CB1 (UK11 pin 19), clock C16M on pin 14. Sample rate 22.2545 kHz. Output: UB10, UB11, then J11 (speaker) and J1. MAME: RAM `$709`, `$729` read 0 | `macii.cpp:283-286`, `905`; `asc.cpp:21-40`, `203-230`, `321-332`, `657-667`; schematic sheet 8; Guide pp.400, 436-441 |
| SWIM | UJ11, at `$5001 6000` mirrored to `$50F1 6000`, register n at + n × `$200` (its A0-A3, pins 37, 40, 41, 42, are A9-A12). IWM mode after reset: each access flips a switch; the newer mode by `$57 $17 $57 $57` to register F. Drives: J8 (drive 1), J6 (drive 2), SEL on VIA1 PA5; a drive acts only on an LSTRB pulse. **On the board, IWM mode:** the access that turns Q6 on (D) reads `$FF`, the next access (E) the status, `$80` at power on, the same on all four byte lanes; MAME reads the new register on the switching access itself | `macii.cpp:393-412`, `876-887`, `906`, `1054`; `swim1.cpp`; `floppy.cpp:3242-3357`; IM III pp.III-33 to 36; Guide p.347; Fred's SE/30, investigation ROM, 2026-11-29 |
| Clock chip | UK4: data on VIA1 PB0, clock PB1, enable PB2; the 1 Hz on VIA1 CA2 (UK12 pin 43). Seconds since 1904 by `$81 $85 $89 $8D`; `$35` write protection; MAME shifts on the falling edge, IM III's order on the rising one. MAME starts from `-rtc` or the host's time | `macii.cpp:433`, `449-451`, `936`; `macrtc.cpp`; IM III pp.III-37, 38 |
| ADB | UL11 (342S0440-B) runs its own firmware (MAME too: a zero file is a dead controller); VIA1 PB4-5 the state, PB3 its interrupt, CB1/CB2 and the shift register the bytes. MAME's keyboard (2) and mouse (3) answer Talk register 3 | `adbmodem.cpp`; `macadb.cpp`; Guide pp.293, 314-322; Linux `via-macii.c` |
| ADB on the board | after a Talk register 3 the controller keeps polling that device on its own, holds its reply and turns PB3 on; the next Talk gets the held reply at once (`2F 194 H 6D+196 01+196 00-197`). M7's ADB test collects it first | investigation ROM round 2, 2026-11-29 (docs/probe/PROBE.md) |
| Sound chip on the board | plays FIFO samples written at `$000`/`$400`, mode 1, stereo; its status `$804` reads `$00` while playing and no flag reaches VIA2 CB1 in 300 ms; from `$800` at power on: `00 01 80 00 00 00 03 00 …` (MAME: all `00`) | investigation ROM rounds 1 and 2, 2026-11-29 |
| VIA count on the board | the busy loop's VIA count is 8058 against MAME's 8025 (`clock 787 kHz` on the line): the 68030 runs the loop 0.4% slower than MAME, not a VIA clock | investigation ROM round 1, 2026-11-29 |
| busy_loop | 20 000 turns give 8025 counts of a VIA timer at 783.36 kHz: about 0.51 µs a turn | `via.c:45-48` |
| The interrupt switch | level 7, autovector 31: the ROM counts presses there from M7. Unverified: the Guide and the MC68030 User's Manual (level 7 taken on each change to it), pages to cite; which of the programmer's switch's buttons it is | M7 design 2.1 |
| Screen rows | from M7, 34 rows of 10 lines: row r at `$FE00 8080 + 640 r` | M7 design 5.2 |
| FPU | MC68882, UI5, on D0-D31; MAME always has one, inside the CPU (no tap reaches it), answering as a 68881. FPIAR holds 32 bits; every arithmetic instruction loads it with its own address | `m68030.cpp:21-25`; `m68kfpu.cpp:1488`, `2457`; schematic pin matrix |

The ROM does not touch VIA1 before step 4, so it relies on the reset state for the first three steps: page 2 shown, overlay on.

## Toolchain

| For | Tool | State |
|---|---|---|
| Assembling, compiling, linking | `m68k-elf-binutils` 2.47 and `m68k-elf-gcc` 16.2.0, from Homebrew. One toolchain for the assembly and the C, built with `-m68030 -ffreestanding -nostdlib`: no C library. | installed 2026-11-21, built from source |
| Running and debugging | `mame` 0.289, from Homebrew, driver `macse30` | installed 2026-11-21, from a bottle |
| On Fred's Linux machine | Ubuntu 24.04's `gcc-m68k-linux-gnu` 13.3 and `binutils-m68k-linux-gnu` 2.42 (the Makefile takes `m68k-linux-gnu-` when there is no `m68k-elf-gcc`); MAME 0.289 built from its tag with only the Mac II driver (`make SUBTARGET=macse30 SOURCES=src/mame/apple/macii.cpp USE_QTDEBUG=0`), named in `local.mk` (not committed) | installed 2026-11-29 |
| Building | a Makefile: `make`, `make test`, `make run` | written in M1 |
| Real board | Fred's ROM-inator as the ROM SIMM, flashed as four chips | owned |
| ROM SIMM chips | four files of 512K, `uc1.bin` to `uc4.bin`, 2M in all; the first byte of each 32-bit word (D24-D31) on `uc4`, then `uc3`, `uc2`, the last (D0-D7) on `uc1`. Joined in that order, the set reads as Apple's code and text (488 known strings against at most 60 in any other order); its first long, `$369D3E50`, is not Apple's sum of the words over 256K, 512K, 1M or 2M | Fred's dump of his ROM-inator, the known-good set, 2026-11-29 |

- **Image:** `build/macse30diag.rom`, 262 144 bytes, plain binary, linked at `$4000 0000`. Its first 8 bytes are the reset stack pointer and start address. A host script writes the checksum into the image after linking.
- **MAME:** the driver is not flagged as imperfect. It needs three files in a `macse30` ROM directory: `97221136.rom` (256K, replaced by our image), `se30vrom.uk6` (8K, the stock video ROM) and `342s0440-b.bin` (1K, the ADB controller's firmware). A missing file is fatal, a wrong checksum only a warning. MAME runs the ADB firmware on an emulated controller, so the tests need Apple's file: Fred's lives in `apple/` (ignored by git, never committed), and `make test` stops without it. The video ROM is our own stand-in (`tools/vrom.py`), with Fred's real one in `apple/` for one case. Its debugger shows registers, memory and breakpoints. `make run` opens the image in MAME's window, to look at the screen without a run on the real SE/30.
- **Fault injection:** a MAME Lua script installs a tap on a range of addresses, for reads or for writes (`space:install_read_tap`, `space:install_write_tap`). The tap gets the address and the data, and can return changed data (checked in MAME's documentation, 2026-11-20). That is exactly a level-2 fault: a read tap on the SCSI chip that clears bit 7 is "data bit 7 reads 0 whatever is written".
- **Limits of taps:** a tap changes data only, so a broken interrupt line cannot be injected this way. MAME may drop a tap when the memory map changes, as when the overlay switches off: the script then reinstalls it.
- **Cases:** a case is one execution of the image in MAME, with no fault or with injected faults. A script runs each case and saves the picture. A host script turns the picture back into 42 lines of text, frame included, with the ROM's own font, and compares them with the case's expected report. Video RAM faults are injected on reads only: the picture MAME keeps stays clean, so the report can still be read from it.
- **Limits of MAME:** it is a model. The ADB controller runs its real firmware, but the keyboard and mouse are emulated at a high level. The FPU is inside MAME's CPU and answers as a 68881. What an absent chip returns is MAME's choice, not the board's.
- **ROM SIMM:** the image is split over the ROM SIMM's four flash chips, one byte of each 32-bit word per chip, and each chip is programmed on its own. `make simm` writes the four files. It comes with the last milestone, where it is first checked with no run: applied to an image Fred has already flashed with success, it must give back the four chip files that worked. **Done early, 2026-11-29:** `make simm` writes `build/simm/uc1.bin` to `uc4.bin` (`tools/simm.py`), our image repeated to the SIMM's 2M as the stock 256K repeats in its address space; `tools/simm.py join` then `split` of the known-good set gives back its four files byte for byte. That set is not ours to share and stays out of the repo. A USB programmer writes the ROM SIMM as a whole (BMOW's is discontinued; the dougg3 design is open and CayMac sells one): worth having if flashing becomes frequent. Someone with only a dead SE/30 needs a ROM SIMM flashed by someone else.

## What the tests can show

There is no broken SE/30 to test on, and a run is costly: the SE/30 is two flights of stairs from the computer, and the flash is slow.

| Where | Shows | Cannot show |
|---|---|---|
| MAME, no fault | the report and its layout | that the real chips behave like MAME's |
| MAME, injected faults | each evidence line appears for its fault | that a real fault looks like the injected one |
| The healthy SE/30 | no false alarm: every line ends in ✓. Reset, video RAM and the addresses are right. | that a fault is caught |
| The healthy SE/30, RAM faults made by hand | a removed SIMM, or tape over one SIMM contact (to try), is reported as it should be | faults on the soldered chips |
| A broken board, at someone else's | the rest | |

- The runs on the real SE/30 are all in the last milestone, close together. Until then every milestone is done in MAME, and adds what only a run can settle to the list below. A run shows the raw values it read.
- A report that is wrong on a broken board can only be found by someone who has one. The image is free to share for that.

## For the real SE/30

What only a run can settle. Each milestone adds its rows, and the last milestone works through the list.

| What | Look at | What each outcome means |
|---|---|---|
| The chip split of `make simm` (open point 3) | First, with no run: the known-good set (done 2026-11-29: it gives back its four files). Then the first run: the frame and the title (shown, 2026-11-29). | Nothing shows: the split, or one of the facts of the next row. |
| The facts steps 1 to 3 rely on: the reset state (page 2 shown, overlay on), the video RAM address, where the picture starts | The frame: whole, and at the edges of the screen. | A picture that is shifted, cut or absent: one of these facts is wrong. |
| No false alarm | Every line of the report. | A line without ✓ on the healthy board is an error of the ROM, or a difference between MAME and the board. The raw values on the line say which. |
| What a read returns where no chip answers: a bus error or a floating value (open point 4) | To design with the register walk. | The walk handles both. This says which one a NO ANSWER is on a real board. |
| The tone (open point 23) | Listen at power on, with the speaker, then headphones on J1. | A short beep, no click: as designed. Nothing: UB10, UB11, the speaker. A click: soften the start. |
| The sound chip's memory and registers (open point 23) | The sound line on the healthy board. | ✓: as designed. A pin line on the healthy board: the real chip keeps less than MAME's; change the test. |
| The sample rate | The sound line. | **Not measured from M7**: on the board neither the status nor the interrupt moved (investigation ROM, 2026-11-29). `TODO.md` item 4. |
| The SWIM's registers (open point 24) | The SWIM line. | ✓: as designed. A line fault on the healthy board: the real chip's status or setup differs. |
| The drives (open point 24) | A board with its internal drive, nothing on J6, a disk in the drive. | `drive on J8, none on J6`, no sound from the drive, the disk unchanged: as designed. `drives on J8 and J6`: J6's sense has no pull-up; "no drive" cannot be trusted there. |
| The clock chip (open point 25) | The clock line. | The right date and time: as designed. A date in 2040 or 1904 on a board whose clock is set: the edge is wrong. |
| Write protection | Boot the stock ROM afterwards: the date and the Control Panel settings. | Unchanged: as designed. |
| ADB (open point 26) | The ADB line, keyboard and mouse plugged in. | `controller, keyboard, mouse`: as designed. `no answer` or garbled on the healthy board: the timing; lengthen the waits. |
| The FPU (open points 8, 27) | The FPU line; if UI5 is socketed, a run without it. | ✓, then `no answer` without it: as designed. A hang without it: the glue gives no bus error; the test needs a timeout of its own. |
| The video ROM's address (open point 7) | The video ROM line. | `checksum 4F71FF1A`: as designed. `no answer`: the board decodes it elsewhere. |
| The names on the board | J8, J6, J11, J1, BT1, Y1, UB10, UB11 printed where the screen says. | Printed: as the screen says. Not: name them as printed. |
| RAM faults made by hand: a removed SIMM, tape over one SIMM contact (to try) | The Main RAM line and its evidence lines. | The fault is reported at the socket that was touched, or the map of data bits to sockets (open point 5) is wrong. |
| The VIAs' addresses (open point 17) | Both VIA lines. | `no answer` on the healthy board: the address is wrong. |
| The busy loop's speed against MAME's | The clock on each VIA line: 783 kHz in MAME. | Within ±25% (590 to 980 kHz): nothing to do. Outside, on a healthy board: the CPU runs the loop at another speed than MAME; scale `VIA_TICKS` (`src/via.c`) by 783 / the kHz shown. |
| Both VIAs on one clock | The two counts. | Equal within 1/64: as designed. Not: drop the comparison for this board. |
| The VIA interrupt levels 1 and 2, and autovectors | The VIA lines, and the summary. | ✓: as MAME. `arrives at level N`: the glue's levels differ. `The ROM crashed (error 25 or 26 …)` during the VIAs: the glue does not autovector. |
| The SCC after power on | Any `arrives at level 4`. | **Answered in M4:** the ROM resets the SCC first; a level-4 interrupt during the VIA tests would now mean the reset did not take. |
| The chip positions | Each chip named on the screen (VIA1 UK12, VIA2 UK11, UC6, UC7), on each of Fred's boards. | As printed: right. Otherwise the board is another revision than 820-0260-10: note it, and the positions per revision. |
| Video RAM, 8 bits wide | A healthy board: the Video RAM line. | ✓: as designed. A fault on a real board names one chip pin. |
| The 6522 reset values (open point 16) | No `register line` evidence on the healthy board. | One: a register thought 0 at reset is not. |
| Where bank B starts (open point 18) | The Main RAM line on a board with all eight sockets filled. | Both sizes right: the probing works on the real glue. SIMM1+2 wrong or empty: the glue puts that bank elsewhere. |
| Which socket of a pair is A | Pull one SIMM of a pair, run. | `SIMMnA` or `SIMMnB: missing or dead` names the socket pulled: write it in the glossary. |
| An empty bank B (open point 19) | A board with only SIMM3 and SIMM4 filled. | `SIMM1+2: empty`: as designed. Sizes for SIMM1+2, or a failure there: a floating bus was read as RAM. |
| 128 MB | Fred's 128 MB board. | `SIMM3+4: 4 x 16MB   SIMM1+2: 4 x 16MB`. |
| Several boards | Fred's SE/30s with different RAM. | Each Main RAM line matches its SIMMs. |
| The SCC's and SCSI's addresses (open point 20) | Both lines. | `no answer` on the healthy board: the address or spacing is wrong. |
| The serial clock | The SCC line. | `3.67 MHz`: as the Guide. Else the board's clock differs; check the bound. |
| The serial ports stay quiet | A modem, or a meter on the modem port's TxD, during the test. | Nothing: as designed. Activity: RTS does not gate the driver on this board. |
| The SCC's recovery time (open point 22) | The SCC line on the healthy board. | ✓: the wait is long enough. Faults that change from run to run: lengthen it. |
| A drive notices only the reset | A board with its drive: the SCSI line, then boot the stock ROM. | ✓ and a normal boot: as designed. |
| No terminator | A board with nothing on SCSI. | `bus lines driven ✓` and the advice: as designed. All lines off with nothing plugged in: this board terminates itself. |
| Register 6 as the A2 reference | No `register line A2` on the healthy board. | One: pick another reference register. |
| `J4` on the board | The board, by the DB-25. | Printed: as the screen says. Not: name the connector as printed. |
| The SCSI interrupt and parity (open point 21) | At the board, if wanted: add the tests. | — |
| The passes run | Leave it on 10 minutes. | `PASS` keeps counting and every line stays ✓: as designed. A line that turns × on a healthy board: a test that does not leave its chip as it found it. |
| The interrupt switch (M7) | Which of the programmer's switch's two buttons is it? Press it once (the first pattern comes within about 2 s), then again, five times, then a sixth. | Patterns 1 to 5, then the report back, the passes going on: as designed. Two patterns for one press: the switch bounces past 300 ms; lengthen it. Nothing: the switch is not level 7 on this board. The tests start again from the checksum: that was the reset button. |
| The grid (M7) | Pattern 1. | A thin white line outside the black frame on all four sides, close to the edges of the glass, the squares square: the monitor is set. A side with no white line: the picture is cut there (width, height or centring). Squares taller than wide, or the reverse: height or width. |
| The shift register's staircase (M7) | Pattern 5; its caption names UE8 (open point 28, answered). | Every step has its lines, above and below: as designed, and on a healthy board the pattern cannot show more. A step empty above or solid below on this board: the labels name the wrong pin, or the pin order is not H first. |
| The tone, timed by the ROM (M7) | Listen once, at the first pass. | A beep of about a third of a second: as designed. A click only: the chip does not play at the ROM's pace; `TODO.md` item 4. |
| ADB, the held reply (M7) | The ADB line over 10 passes, keyboard and mouse plugged in. | ✓ every pass: as designed. `~`: a held reply the ROM did not collect; its line says how often. `×` with `interrupt to VIA1 PB3 stays on` every pass: three collections are not enough on the real controller; `TODO.md`. |
| The 8×10 text (M7) | Read the screen at arm's length. | Readable, the frame unbroken: as designed. |
| A removed SIMM, from M7 | Main RAM after the first slices. | `SIMMnX: missing or dead` from the quick test, then `SIMMnX: 8 bits wrong N times in the cell test`: the cell test now tests it too. |
| A press with no report (M7) | Press during the first second, or after a video RAM fault. | Nothing changes on the screen: as designed (no workspace yet, or the report stopped). |
| The cell test's speed | Time one RAM pass with a watch, at the board's RAM size. | Near MAME's 5.5 s per MB: as measured in MAME. Much slower: the march can be sped up (unrolled loops). |
| The RAM zone moves | Watch it during a slice. | The MB count moves about every half second: as designed. |
| A bad SIMM, by hand | Tape over one SIMM contact (to try), or a SIMM known bad. | Its socket named under Main RAM within the first slice. |
| The data cache | The cell test on a SIMM known bad. | Its wrong reads found: the reads reach the RAM. |

## Milestones

M1 to M6 are done in MAME. M7 holds every run on the real SE/30.

| Milestone | Contents | Done when |
|---|---|---|
| M1 Hello | toolchain, `make`, `make test`, `make run`; steps 1 to 3; the frame, the title and the lines up to Video RAM | the case with no fault, and the cases with an injected ROM or video RAM fault, give their expected reports. **Done 2026-11-21** ([docs/m1-hello/](m1-hello/)) |
| M2 VIAs | C, the workspace, the exception vectors, the register walk, VIA1 and VIA2 (step 4) | the cases with injected VIA faults give their expected reports. **Done 2026-11-21** ([docs/m2-vias/](m2-vias/)) |
| M3 Main RAM | step 5 | the cases with injected RAM faults give their expected reports, per bank and SIMM. **Done 2026-11-21** ([docs/m3-ram/](m3-ram/)) |
| M4 SCC and SCSI | two more tables for the register walk | the cases with injected bus faults give their expected reports. **Done 2026-11-21** ([docs/m4-scc-scsi/](m4-scc-scsi/)) |
| M5 The rest | sound, SWIM, clock chip, ADB, FPU, video ROM | every line reads as expected in MAME, and what MAME cannot model is on the list for the real SE/30. **Done 2026-11-21** ([docs/m5-rest/](m5-rest/)) |
| M6 Passes | repeated passes, the long RAM test | a fault injected in one pass only is caught and stays on the screen. **Done 2026-11-21** ([docs/m6-passes/](m6-passes/)) |
| M7 Real SE/30 | `make simm`, checked against the known-good set; then the runs, working through "For the real SE/30" | every line ends in ✓ on the healthy SE/30, and a removed SIMM is reported at its socket. **In progress:** `make simm` and the SWIM fix done 2026-11-29; the fixes from the first runs in [docs/m7-real/](m7-real/), waiting for Fred's run |

## Not in scope

- Booting the Mac, or staying in the machine.
- Board locations (level 3). Later, as a lookup table from the netlist.
- A report over the modem port, for boards where the CPU cannot write video RAM. Later, as an option.
- Faults that stop step 1: no clock, no reset, a dead CPU, a ROM that is not selected.
- What the CPU cannot read back: the sound output stage, the floppy mechanism, the analog board and CRT.
- Other Macs. The IIx and IIcx share the stock ROM and most of the map: later.

## Open points

1. Does MAME start with a ROM of the wrong checksum, and with a dummy `se30vrom.uk6`? Expected: it warns and runs. **Answered in M1 (2026-11-21):** yes, with a warning and no key wait, once the third file `342s0440-b.bin` is there too (zeros do).
2. How the Lua script is started, saves the picture and ends the run. The functions exist (`video:snapshot()`, `machine:exit()`); the command-line options (`-autoboot_script`, running without a window) were read in a summary only. **Answered in M1 (2026-11-21):** `-autoboot_script` with `-video none`; `screen:snapshot(path)` writes the PNG with no window, and `manager.machine:exit()` ends it. `tests/bench.lua` is the working form.
3. Which byte of each 32-bit word goes on which of the ROM SIMM's four chips, and the size each chip's file must have. For M7, first against the known-good set. **Answered 2026-11-29** from the known-good set (see the hardware facts): 512K per chip, D24-D31 on `uc4` down to D0-D7 on `uc1`. The first run, 2026-11-29, showed the frame and the title.
4. On a real board, does a dead or absent chip give a bus error or a floating read? The walk must handle both. **M2 (2026-11-21):** it does (probes catch the bus error; no bit following a write is NO ANSWER); which one a board gives is still open, and only a broken board shows it.
5. Which data bits go to which SIMM socket, and which byte of the data bus the 8-bit chips use. From the schematic. **M3 (2026-11-21):** the sockets' data lines are answered from the schematic (see the hardware facts); which socket of a pair is A is a run in M7; the 8-bit chips are open point 17.
6. How VIA2's RAM-size pins place bank B, and what main RAM is reachable when a VIA is dead. **M3 (2026-11-21):** the ROM finds bank B by probing where bank A ends, so it does not depend on the answer (open point 18 for the real glue); with a VIA dead, main RAM is not tested.
7. The video ROM's address: MAME and the wiki differ. **M5 (2026-11-21):** the test reads `$FEFF E000`-`$FEFF FFFF`, the top 8K, which is the ROM in either case if only A0-A12 are decoded; a run shows it.
8. Whether MAME emulates the FPU on this driver: no FPU device was found in its source file. **Answered in M5 (2026-11-21):** yes, inside the 68030 core (`m68030.cpp:21-25`), as a 68881.
9. Which registers of each chip hold a written value (SCSI, SWIM, sound). From the datasheets. **Answered in M4 and M5 (2026-11-21)** for MAME (the SCSI chip's from its manual; the SWIM's setup register and the sound chip's RAM and volume from MAME and ASCTester); the real chips: open points 23, 24.
10. A public-domain 8×8 font, with the box characters of the frame. **Answered in M1 (2026-11-21):** unscii-8 by viznut, `font/README.md`.
11. For M1: where the frame's bottom edge sits (under the last line, or at the bottom of the screen), and what the report does when it is longer than the 40 rows inside the frame. **Half answered in M1 (2026-11-21):** the frame fills the screen, with the summary on the last row inside it. A report longer than the frame cannot happen before main RAM: decided in M3. **Answered in M3 (2026-11-21):** caps per test, and past row 38 the line `and more not shown`.
12. For M6: whether video RAM is retested in the later passes, one cell at a time with its value put back. **Answered in M6 (2026-11-21):** its data and address lines, in every pass from the second, each byte put back; its cells at power on only.
13. For M7: how the chip files reach the computer with the flasher, and how the screen comes back to the agent. A phone photo can be read.
14. Which video RAM chip holds which data bit: from the schematic. **Answered (2026-11-21):** UC7 D24-D27, UC6 D28-D31; video RAM is 8 bits wide on the real board, not 32 as in MAME.
15. The 68030's reset state, USP and MSP, from the MC68030 User's Manual by page (docs/m1-hello/HELLO_DESIGN.md §2, unverified fact 3). MAME implements them; a healthy board never exercises USP and MSP.
16. The 6522's registers after reset (DDRA, DDRB, ACR, PCR, IER at 0), from the R6522 datasheet by page: the register line check takes them as its reference. From the second pass (M6) it meets DDRA `$10` (VIA1) and `$C0` (VIA2), IER `$87`, the rest put back by their tests: none equals its references (docs/m6-passes/PASSES_DESIGN.md, 5.2).
17. The VIAs' real addresses and bus lanes (`$50F0 0000`, 8-bit ports on D24-D31), from the Guide to the Macintosh Family Hardware and the MC68030 User's Manual (dynamic bus sizing).
18. Where bank B starts on the real glue: 4 × the SIMM size (Guide p.167, inferred) or as MAME. The ROM probes; a run checks the sizes it finds.
19. What an empty bank B, or space past the RAM, gives on the real board: a floating value, a mirror, or a bus error (Guide p.193 and p.135 differ). All three read as empty.
20. The SCC's and SCSI chip's real addresses and register spacing on the SE/30: the Guide gives the SCC's range only.
21. The SCSI interrupt (IRQ to VIA2 CB2: MAME inverts it, the schematic shows no inverter) and the parity line: to add in M7, at the board.
22. The Z8530's recovery time between accesses, from its datasheet: the ROM waits about 4 µs.
23. The real sound chip: its RAM reads back in mode 0, its volume register keeps bits 5-7, its state at power on, and the "empty" and "half" flags it raises at FIFO start (`asc.cpp:647-654`); whether the tone is heard, at volume 3 of 7, with no click. **2026-11-29 (investigation ROM):** its memory and pins pass; it plays FIFO samples in every way tried; its status stays `$00` and no interrupt reaches VIA2; its registers at power on are in the hardware facts. Why no flag: open, `TODO.md` item 4.
24. The real SWIM: its status (bits 0-5 the mode), its newer mode's setup register at 13; the drives' "installed" sense with nothing on J6 (a pull-up?); a drive enabled for microseconds with no LSTRB stays still (and for up to 1 s with A2 stuck low); a board with LSTRB stuck high could eject a disk while the drive is enabled.
25. The real clock chip's edge (IM III's order: the rising one). A read command garbled on a broken PB0 could become a write: writing the protection first too would shield it (Fred decided one write, at the end).
26. ADB on the real VIA and controller: the 50 µs wait after the command byte, the real devices' register 3 replies, whether the controller holds a reply at power on. **2026-11-29 (investigation ROM):** the waits work; the keyboard answers `6x 09`, the mouse `6x 01` (the first nibble's low bits random, as the protocol says); the controller holds a reply after a Talk register 3, and M7 collects it.
27. A missing or dead FPU: a bus error from the glue (then `no answer`) or a hang.
28. The video shift register's position on the board (the 74LS166 of pattern 5): to read on Fred's board and add to pattern 5's caption. **Answered 2026-11-29 (Fred's photo):** UE8, printed `LS166`; pattern 5's caption names it.

## References

- [Recon](https://recon-68k.github.io): tests, supported Macs.
- [Diagnostic Serial Console](https://retrotechwiki.com/Diagnostic_Serial_Console) (RetroTech wiki): the Serial Test Manager's commands, test numbers, result format and the SE/30 map.
- [MAME, `macii.cpp`](https://github.com/mamedev/mame/blob/master/src/mame/apple/macii.cpp): the `macse30` driver.
- [Mac ROM-inator II](https://bigmessowires.com/mac-rom-inator-ii/) and its [programming page](https://www.bigmessowires.com/mac-rom-inator-ii-programming/).
- [mac-rom-simm-programmer](https://github.com/dougg3/mac-rom-simm-programmer): the open programmer.
- Doug Brown, "Finding a broken trace on my old Mac with the help of its ROM diagnostics" (December 2025): cited by the wiki, not read yet.
