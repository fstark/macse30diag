# M5 The rest — Detailed Design

Implements the specification in [REST.md](REST.md), within the ladder and rules of [SPEC.md](../SPEC.md) and the conventions of [STYLE.md](../STYLE.md), the user first ([AGENTS.md](../../AGENTS.md)).

---

## 1. Files

```
src/
  sound.c   new  the sound chip (UE10): memory, registers, interrupt, sample rate, tone
  swim.c    new  the floppy controller (UJ11) and the drives on J8 and J6
  rtc.c     new  the clock chip (UK4): 1 Hz, seconds, date, write protection
  adb.c     new  ADB (UL11): the controller, the keyboard and the mouse
  fpu.S     new  the FPU (UI5): register walk through FPIAR, a computation (assembly: GCC emits no FPU code here)
  fpu.c     new  the FPU's line and evidence (C, no FPU instruction)
  vrom.c    new  the video ROM (UK6): identification block, address lines, checksum
  text.c         pin_evidence: "UE10 pin 17 (D29): reads 0 whatever is written"
  diag.h         the new results and calls
  main.c         the six tests after SCSI
  start.S        an exception during a probe returns -1 from the probe (the FPU's F-line)
  report.S       title 0.5
tools/vrom.py   new  the stand-in video ROM
tools/bench.py       case lines mame:, rtc:, vrom:; -rtc, TZ=UTC; SECONDS = 4; {VCRC}, {VCRC_RD}
tests/bench.lua      the M5 faults
tests/cases/         the M5 cases; every earlier case gets title 0.5 and the six lines
Makefile             apple/ for the Apple files; the stand-in; roms-real/
.gitignore           apple/
```

- **The register walk** (`walk.c`) serves the SWIM's newer mode, where one register holds a whole byte (5.2). The sound chip's memory, the FPU and the video ROM are not register files: like video RAM (M1) and main RAM (M3), they get a memory test with their own address lines, and their evidence names the chip's pins (`pin_evidence`, 6).
- **One file per chip**, as `scc.c` and `scsi.c`. Each has `NAME_test(...)` and `NAME_report(...)`; main calls them in screen order.

## 2. Hardware Used

MAME citations are tag `mame0289`: `macii.cpp` is `src/mame/apple/macii.cpp`, `asc.cpp` `src/devices/sound/asc.cpp`, `swim1.cpp` `src/devices/machine/swim1.cpp`, `floppy.cpp` `src/devices/imagedev/floppy.cpp`, `macrtc.cpp` `src/mame/apple/macrtc.cpp`, `adbmodem.cpp` and `macadb.cpp` in `src/mame/apple/`, `m68kfpu.cpp` and `m68030.cpp` in `src/devices/cpu/m68000/`. "Guide": *Guide to the Macintosh Family Hardware*, 2nd ed., printed page. "IM III": *Inside Macintosh* vol. III. "Schematic": the redraw of 050-0253-01, sheet n/10 and the pin matrices. "Measured": a MAME 0.289 experiment of 2026-11-21 (Lua driving the chips after the ROM halts; scripts in the session's scratchpad), not yet a case.

| What | Value | Source |
|---|---|---|
| **Sound chip** | Apple Sound Chip, UE10, at `$5001 4000`, mirrored to `$50F1 4000` (used); a byte per address; MAME `asc_device` at C15M | `macii.cpp:905`, `930`; Schematic 8/10 |
| UE10 pins | D0-D7 (CPU D24-D31) on 22, 21, 20, 19, 18, 17, 16, 15; A0-A11 on 41, 42, 43, 44, 1, 2, 3, 4, 7, 8, 9, 10; INT 13 (`SNDINT*` to VIA2 CB1); clock C16M on 14; crystal Y3 16.9344 MHz on 24, 25 | Schematic 8/10 and pin matrices |
| ASC map | `$000`-`$7FF` 2K of RAM (FIFO A, FIFO B); `$800` version, `$801` mode (0 off, 1 FIFO), `$802` control (bit 1 stereo), `$803` FIFO mode, `$804` FIFO status (bit 0 A half empty, 1 A full; 2, 3 for B; a read clears it and the interrupt), `$806` volume (bits 5-7 to the Sony chips), `$807` clock rate (0: 22.25 kHz) | `asc.cpp:21-40`, `321-332`; Guide pp.436-441 |
| ASC in mode 0 | RAM reads back what was written; `$806` keeps bits 5-7 on real chips (ASCTester: `$EE` reads `$E0`), all 8 in MAME. MAME bug: RAM `$709` and `$729` read 0 | `asc.cpp:299-306`, `657-667`, `698-701`; measured |
| ASC interrupt | in mode 1, half empty: status bit 0 and the interrupt when FIFO A's count passes `$1FF`; 512 samples after a fill of `$3FE` bytes, 22.98 ms. VIA2 CB1 goes low: its flag is IFR bit 4 (PCR 0 at reset, negative edge); VIA2 is level 2 | `asc.cpp:203-230`; `macii.cpp:283-286`; `6522via.cpp:45-46`, `273`; measured |
| Sample rate | 22.2545 kHz (C15M / 704); MAME 22 257 Hz, measured 22 260 Hz against VIA1 T2 | Guide p.400, p.438, p.472; `asc.cpp:110`, `123`; measured |
| MAME and the FIFO | mode writes and `$803` bit 7 do not reset it; every access at `$800` and above brings the chip up to date; `-sound none` still runs it | `asc.cpp:309`, `436-467`; measured |
| Sound output | UE10 PWM to UB10, UB11 ("SONY SND"), then the speaker jack J11 and the phone jack J1 | Schematic 8/10; Guide pp.438-441 |
| **SWIM** | UJ11, at `$5001 6000`, mirrored to `$50F1 6000` (used); register n at + n × `$200` (its A0-A3 are A9-A12); D0-D7 on CPU D24-D31; MAME `swim1_device` | `macii.cpp:393-412`, `906`, `1054`; Schematic 7/10 |
| SWIM, IWM mode (after reset) | each access to register n flips a switch: 0-7 the phase lines CA0, CA1, CA2, LSTRB low/high, 8/9 drive enable off/on, A/B drive 1/2, C/D Q6 low/high, E/F Q7 low/high. Q6 on, Q7 off: a read gives the status (bits 0-4 the mode, bit 5 enabled, bit 7 the drive's sense line). Q6 and Q7 on, drive off: a write to F writes the mode | `swim1.cpp:147-172`, `446-457`, `583-589`, `646-659`; IM III pp.III-33 to 36 |
| SWIM, MAME quirk | a read of an odd register with Q6 and Q7 on writes mode 0 | `swim1.cpp:153-154`, `583-589` |
| SWIM, newer mode | entered by writing `$57`, `$17`, `$57`, `$57` to F with nothing between; then writes at 0-7, reads at 8-15; setup (write 5, read 13) holds a whole byte; mode reads with bit 6 set; back with `$F8` to register 6 | `swim1.cpp:184`, `209-222`, `303-327`, `554-581`; Linux `drivers/block/swim.c:40-61`, `223-246` |
| Drives | J8 internal = drive 1 (register A), J6 external = drive 2 (B). SEL is VIA1 PA5. With the drive enabled, CA0-CA2 high and SEL low select its "drive installed" sense: status bit 7 = 0 when a drive is there. A drive acts only on an LSTRB pulse (step, eject, motor) | `macii.cpp:437-442`, `876-887`; `floppy.cpp:3242-3357`; IM III pp.III-34 to 36; Guide p.347, Tables 9-8, 9-10; measured |
| MAME's drives | a SuperDrive on each connector, no disk; `-fdc:0 ""` or `-fdc:1 ""` takes one away | `macii.cpp:1058-1059`; measured |
| **Clock chip** | UK4: pin 6 data (VIA1 PB0), 7 clock (PB1), 5 enable (PB2, 0 = on), 1 the 1 Hz (VIA1 CA2, UK12 pin 43); crystal Y1; battery BT1 through D1, D2 | Schematic 5/10; `macii.cpp:433`, `449-451`, `936` |
| Clock protocol | MSB first; a read command `$81`, `$85`, `$89`, `$8D` gives seconds bytes 0-3 (low first); then 8 clocks with PB0 an input. MAME shifts on the falling edge, the real chip on the rising one (IM III's order): three ORB writes per bit work for both. `$35` is write protection (bit 7 on): write-only. End every read with a write | IM III pp.III-37, III-38; `macrtc.cpp:171-238`, `352-393`; measured |
| Clock time | seconds since 1904-01-01; MAME starts from the host's time or `-rtc YYYYMMDDhhmmss` (local time, year kept modulo 100: `20400206062816` gives 0, that is 1904-01-01 00:00:00). CA2 falls every second (IFR bit 0); the count changes half a second from it | `macrtc.cpp:89-141`; `machine.cpp:177-237`; `dirtc.cpp`; measured |
| MAME and write protection | honoured; off at reset | `macrtc.cpp:121`, `280-283`; measured |
| **ADB** | UL11 (342S0440-B): VIA1 PB4-5 the state (0 command, 1 even, 2 odd, 3 idle), PB3 its interrupt (0 = on), CB1 its shift clock, CB2 the data; VIA1's shift register (SR, register 10; ACR `$0C` in, `$1C` out; IFR bit 2 a byte done). Ports J9, J10 | Guide Fig 8-2 p.293, pp.314-322; `macii.cpp:428-451`, `1016-1025`; Linux `drivers/macintosh/via-macii.c` |
| ADB in MAME | the controller runs Apple's firmware on an emulated PIC1654S: dead with a zero file. The keyboard (address 2) and the mouse (3) are always attached and answer Talk register 3 with `$22 $01` and `$23 $01` | `adbmodem.cpp:4-55`; `macadb.cpp:627-631`, `704-725`, `908-914`; measured |
| ADB timing | a command byte done 0.26-0.30 ms after the SR write (up to 4.4 ms while the controller polls); a Talk with its reply 5.5 ms; no device: PB3 on at the first byte (3.4 ms). After idle the controller repeats the last command by itself and holds the reply: the next command then gets PB3 on after its command byte | measured; `via-macii.c:215-216`, `436-449`, `494-498` |
| **FPU** | MC68882, UI5, on D0-D31 (pins 3, 2, 1, 68, 67, 66, 65, 64, 62, 60, 59, 58, 57, 56, 55, 54, 50, 49, 48, 47, 46, 45, 44, 42, 40, 39, 38, 37, 36, 35, 34, 33 for D0 to D31), coprocessor 1 | Schematic, pin matrix; FPU UM p.4-18 |
| FPU in MAME | always there (inside the CPU core, off the bus); FPIAR holds all 32 bits; FMOVECR `$00` is pi; an undefined FMOVECR offset stops MAME | `m68030.cpp:21-25`; `m68kfpu.cpp:1571-1689`, `2457`, `2489` |
| No FPU | an FPU instruction takes the F-line exception (vector 11) when the coprocessor cycle ends in a bus error | MC68030 UM p.8-10; `m68k_in.lst:62-200` |
| **Video ROM** | UK6 (341-0650, a 2764): 8K at `$FEFF E000`-`$FEFF FFFF`, a byte per address; D0-D7 (CPU D24-D31) on pins 11, 12, 13, 15, 16, 17, 18, 19; A0-A12 on 10, 9, 8, 7, 6, 5, 4, 3, 25, 24, 21, 23, 2 | `macii.cpp:916`, `1172-1173`; Schematic, pin matrices |
| Its last 20 bytes | DirectoryOffset +`$1FEC`, Length +`$1FF0`, CRC +`$1FF4`, RevisionLevel +`$1FF8`, Format +`$1FF9` (1), TestPattern +`$1FFA` (`$5A932BC7`), Reserved +`$1FFE` (0), ByteLanes +`$1FFF` (`$0F`) | Designing Cards and Drivers, 3rd ed., pp.156-160 |
| Its checksum | over Length bytes ending at the top: rotate left 1, add the byte; the CRC field counts as 0 | the same; **checked on Fred's `se30vrom.uk6` (2026-11-21)**: Length `$2000`, CRC `$4F71FF1A` computed and stored alike, ByteLanes `$0F` |

**Unverified facts**, each with its check:

1. **The real ASC's RAM reads back in mode 0, and `$806` keeps bits 5-7** (ASCTester README, github.com/dougg3/ASCTester: `$EE` reads `$E0`); its state at power on; the start flags dropped by one read of `$804` (`asc.cpp:647-654`). *Check*: M7, the sound line on the healthy board.
2. **The real sample rate is 22.25 kHz**, from the same master clock as VIA1 (so the measure does not depend on the oscillator). *Check*: M7, the sound line reads `22.3 kHz`.
3. **The tone is heard, at a moderate level (volume `$60`), with no click.** *Check*: M7, by ear.
4. **The SWIM's status bits 0-5 read the mode, and its newer mode reads its setup register at 13.** *Check*: M7, the SWIM line on the healthy board.
5. **The drive's "installed" sense on the real board**: J8 with its drive reads 0, J6 with nothing plugged reads 1 (a pull-up). *Check*: M7, a board with an internal drive and nothing on J6.
6. **A drive enabled for microseconds, with no LSTRB, does not spin, step or eject** (nor for up to 1 s when A2 is stuck low; nor with CA0-CA2 at 111, the eject address, unless LSTRB is stuck high on the board). *Check*: M7, by ear and eye, with a disk in the internal drive.
7. **The real clock chip latches on the rising edge.** *Check*: M7, the clock line shows the right date.
8. **ADB timing on the real VIA and controller** (the 50 µs wait after the command byte); the real devices' register 3 replies (handler not `$00` or `$FF`, reserved bits 0); whether the controller holds a reply at power on. *Check*: M7, the ADB line with a keyboard and mouse.
9. **A dead or absent FPU gives a bus error** (the glue's timeout) rather than a hang. *Check*: M7, if UI5 is in a socket: remove it, the FPU line reads `no answer`.
10. **The real 68882 needs nothing more than FMOVE to FPIAR and a computation to answer** (MAME's model is a 68881's). *Check*: M7, the FPU line.
11. **The video ROM answers at `$FEFF E000`** on the board (MAME; the wiki says `$FEFF 0000`, whose top 8K is the same place if only A0-A12 are decoded). *Check*: M7, the video ROM line shows `4F71FF1A`.

## 3. Memory Layout

Unchanged. Each new file keeps its result in its own `.bss` struct (4). The video ROM test reads the ROM where it is: no copy.

## 4. Conventions and Interfaces

```c
/* diag.h, M5 additions */

/* text.c: one evidence line about a chip pin.
   "UE10 pin 17 (D29): reads 0 whatever is written" */
void pin_evidence(const char *pos, uint8_t pin, const char *signal, const char *what);

/* sound.c */
struct sound_result {
    uint8_t  flags;               /* NO_ANSWER, DATA_FAIL, LINES_FAIL, IRQ_FAIL, TIMERS_FAIL */
    uint8_t  zero, one, pair;     /* data bits, as struct result */
    uint16_t lines_bad;           /* bit k: A<k> has no effect */
    uint8_t  irq_why;             /* IRQ_NEVER, or needs VIA2 */
    uint8_t  rate_why;            /* RATE_NONE, RATE_NEEDS_VIA1, RATE_NO_SAMPLE, RATE_OFF */
    uint32_t rate10;              /* the sample rate in 10 Hz units; 0 when not measured */
    uint8_t  toned;               /* the tone was played */
};
void sound_test(const struct result *via1, const struct result *via2, int tone, struct sound_result *r);
int  sound_report(const struct sound_result *r);

/* swim.c */
struct swim_result {
    struct result walk;           /* lines_bad (A0-A3), zero, one, pair, flags */
    uint8_t why;                  /* SWIM_NO_MODE: does not switch modes */
    uint8_t drives;               /* bit 0: J8, bit 1: J6; 0xFF: not tested (needs VIA1) */
};
extern const struct chip swim_chip;
void swim_test(const struct result *via1, struct swim_result *r);
int  swim_report(const struct swim_result *r);

/* rtc.c */
struct rtc_result {
    uint8_t  needs;               /* 1: VIA1 cannot be used */
    uint8_t  ticked, one_hz;      /* the seconds advanced; CA2 fell */
    uint32_t seconds;             /* the last value read, seconds since 1904 */
};
void rtc_test(const struct result *via1, struct rtc_result *r);
int  rtc_report(const struct rtc_result *r);

/* adb.c */
struct adb_result {
    uint8_t needs, answers;       /* VIA1 cannot be used; the controller clocked a byte */
    uint8_t why;                  /* ADB_INT_ON: PB3 stays on; ADB_ENDLESS: a reply never ends */
    uint8_t answered, garbled;    /* bit 0: keyboard, bit 1: mouse */
    uint8_t reply[2][2];          /* the keyboard's and the mouse's two bytes, for M7 */
};
void adb_test(const struct result *via1, struct adb_result *r);
int  adb_report(const struct adb_result *r);

/* fpu.S: -1 if the FPU does not answer (an exception during the probe), else 0 */
struct fpu_result {
    uint32_t zero, one;           /* FPIAR bits that read 0 / 1 whatever is written */
    int32_t  product;             /* 3 x 7, through FP0 */
    int32_t  pi10000;             /* pi x 10000, rounded */
};
int  fpu_test(struct fpu_result *r);
int  fpu_report(int answered, const struct fpu_result *r);

/* vrom.c */
struct vrom_result {
    uint8_t  flags;               /* NO_ANSWER, DATA_FAIL, LINES_FAIL, BLOCK_MISSING, CRC_FAIL */
    uint8_t  zero, one;           /* data bits read 0 / 1 against the block's known bytes */
    uint16_t lines_bad;           /* bit k: A<k> has no effect */
    uint32_t crc, stored;         /* computed, and the block's */
};
void vrom_test(struct vrom_result *r);
int  vrom_report(const struct vrom_result *r);
```

- **`needs VIA1`** means what it means for the SCC: VIA1 answered, its register and data lines passed, its timer 2 counts. `needs VIA2`: VIA2 answered, its register and data lines passed. Both become shared calls, `int via1_usable(const struct result *)` and `int via2_usable(const struct result *)` in `via.c` (declared in `diag.h`); `scc.c` uses the first in place of its own.
- **Every chip access goes through the probes**: a bus error is `no answer`. The video ROM's 8K are read through `probe_read8` too.
- **An exception during a probe returns −1 from the probe** (`start.S`, `exception`: `probe_active` set and SP inside the workspace's stack, `STACK_LOW`..`STACK_TOP`, as `buserr` checks → `probe_fault`). The FPU's probe needs it: no FPU is an F-line exception, not a bus error. Before `c_entry`, `.bss` is not cleared and page 1 holds video RAM patterns, so the SP check keeps a crash in steps 1-3 a crash.
- **Elapsed time** on VIA1 T2 is always a difference mod 2^16, and every wait timed by T2 also has a cap on reads, so a T2 that counts wrong (`via1-timers-differ`) cannot hang a test.
- **VIA1 PA5** (the drives' SEL) is written through register 15 (port A without handshake), so CA2's flag (the clock chip's 1 Hz) is not cleared by the access.
- **`fpu.S` is assembled with `-m68030 -m68882`** (`-Wa,-m68882`): only it holds FPU instructions.
- **Waits** are bounded by VIA1's timer 2 where the test needs VIA1 anyway (the clock chip, ADB, the sample rate), and by a count of chip reads otherwise (5).

## 5. Routines

### 5.1 Order (`main.c`)

```
... SCC, SCSI (M4)
sound_test(&r1, &r2, 1, &snd) ; sound_report      | tone = 1: the first pass (always, until M6)
swim_test(&r1, &sw)          ; swim_report
rtc_test(&r1, &rt)           ; rtc_report
adb_test(&r1, &ad)           ; adb_report
fpu_report(fpu_test(&fp) == 0, &fp)
vrom_test(&vr)               ; vrom_report
summary
```

### 5.2 The sound chip (`sound.c`)

Base `$50F1 4000`; every access through the probes. Mode 0 throughout but for the interrupt, the rate and the tone.

```
first:    $801 = 0 (mode 0: the chip's state at power on is not documented)
answer:   $000 = $28, $7FF = $00, read $000; $000 = $00, $7FF = $28, read $000
          (as the walk's: a bus error, or no bit following, is NO ANSWER)
data:     for n in 0..7: $000 = 1<<n, $7FF = ~(1<<n), read $000;
                         $000 = ~(1<<n), $7FF = 1<<n, read $000     -> zero, one
          then the pair, as walk.c's data_lines
address:  (data passed) $000 and $001, $002, $004 .. $400 = $55;
          for k in 0..10: $(1<<k) = $AA; $000 must read $55 and $(1<<k) $AA, else A<k> has no effect;
          $(1<<k) = $55
          A11: $006 = $5A, $806 = $A0: $006 must read $5A, $806 & $E0 must read $A0; then $806 = 0
          ($709, $729 never touched: MAME reads them 0)
interrupt and rate (address lines passed):
          VIA2 IFR = $10; read $804; $806 = 0, $802 = 0, $807 = 0, $801 = 1 (FIFO)
          write $80 (silence) to $000, $3FE times
          read $804 once, VIA2 IFR = $10           | a real chip flags "empty" and "half" at FIFO start,
                                                   | before any sample (asc.cpp:647-654): drop them
          if VIA1 usable: VIA1 T2 = $FFFF
          wait for $804 bit 0 (each read of $804 clears it; at most 60 000 reads)  -> no: RATE_NO_SAMPLE
          c1 = VIA1 T2; VIA2 IFR bit 4 must be set (else IRQ_NEVER), then VIA2 IFR = $10
          write $80 to $000, $200 times              | the count was $1FE or less: at most $3FE after
          wait for $804 bit 0 (at most 60 000 reads)                                 -> no: RATE_NO_SAMPLE
          c2 = VIA1 T2; d = (c1 - c2) mod 2^16
          rate in 10 Hz units = (512 x 78 336 + d / 2) / d   (rounded; shown to 100 Hz, design 6)
          wait for the FIFO to drain: 30 ms (VIA1 T2, and at most 60 000 reads of $800); $801 = 0
          outside +-5% of 22.25 kHz (21.14 to 23.36): RATE_OFF
```

- The 512 samples between two half-empty points are exact whatever the speed of the writes: the measure needs no calibration (measured: 18 014 to 18 025 VIA counts from run to run, 22.25 to 22.27 kHz, shown `22.3 kHz`).
- VIA2's flag is only looked at, never enabled: the CPU stays masked. VIA2 not usable: `not tested: interrupt, needs VIA2`. VIA1 not usable: the waits are counted in reads, the rate is not measured, `not tested: sample rate, needs VIA1`.
- **The tone** (`tone` set and every test above passed): `$801 = 0`, `$806 = $60` (volume 3 of 7), `$807 = 0`, `$802 = $02` (stereo), `$803 = $80` (clears the FIFO on the real chip), read `$804`, `$801 = 1`. A square wave: 11 bytes of `$C0`, 11 of `$40` (1 012 Hz), each byte to `$000` and then to `$400`, both FIFOs in step. Fill `$3FE` pairs, read `$804` once (the start flags), then 13 times: wait for `$804 & $05` (at most 60 000 reads), write `$200` pairs: 345 ms. Then two blocks of `$200` pairs of `$80`, each after a half-empty point, a 30 ms wait, and `$801 = 0`, `$806 = 0`, `$802 = 0`. (One silent block is not enough: MAME then replays a stale byte.)
- Never touched: `$E00` (MAME raises the interrupt there), `$1000`-`$1FFF`. A FIFO is never filled past `$3FE`: the real chip's "full" interrupt is not understood (`asc.cpp:71-72`).

### 5.3 The SWIM and the drives (`swim.c`)

`iwm(n)`: an access to register n in IWM mode (a read, its value kept); `ism_w(n, v)` a write at n, `ism_r(n)` a read at 8 + n. Every access probed. Register 7 (LSTRB high) is never accessed. F is never read.

```
         each read is status-like (bits 0-5 mostly 0) or $FF-like (mostly 1): a majority over bits 0-5,
         so one stuck data bit cannot flip it. In order, stopping at the first failure (the prototype's):
answer:  L0: read D -> status-like, else NO ANSWER (a dead or silent chip; A0 stuck low reads C twice);
         then read 8 once (the enable off: A2 stuck low turned D into 9)
lines:   L1 (A0): read C -> $FF-like                  L2 (A1): read D, E -> status-like, C -> $FF-like
         L3 (A2): read D, 8 -> status-like, C -> $FF-like   L4 (A3): read D, 4 -> status-like, C -> $FF-like
         a later failure: that line has no effect; the chip is left alone (as the prototype)
data 0-4 (IWM mode register): read D; for v in $01 $02 $04 $08 $10 $1E $1D $1B $17 $0F:
         write v to F, read E: bits 0-4 must read v      -> zero, one (bits 0-4); then F = $00, read E, read C
         a failure: reported; the newer mode and the drives are not tried
newer mode: read E, 8, D; write $57, $17, $57, $57 to F; ism_r(6) bit 6 must be set, else SWIM_NO_MODE
data 0-7 (walk): walk(&swim_chip): register 5 (setup) for every bit, mask $FF; far register 3 (parameter RAM)
back:    ism_w(5, $00); ism_w(6, $F8); read E, C, D; write $00 to F; read E, C
drives (needs VIA1; everything above passed):
         VIA1 PA5 an output, low (DDRA, and register 15 read-modify-written; other bits untouched)
         read D; write $04 to F (mode bit 2: the enable drops at once); read E
         for J8 (A), J6 (B): read 6 (LSTRB low), 1, 3, 5 (CA0-CA2 high: "installed");
             read A or B, read 9 (enable); wait 10 us; read E: bit 7 = 0 -> a drive; read 8 (enable off)
         read 0, 2, 4, 6, A; read D; write $00 to F; read E, C; VIA1 DDRA and register 15 as found
```

- `swim_chip` is a `struct chip` for the walk only: `rd` = `ism_r`, `wr` = `ism_w`, base `$50F1 6000`, stride `$200`, walk_reg 5 × 8, mask `$FF`, far_reg 3, probe bits `$28`, no `set`/`lines` (the lines were checked in IWM mode), line names `A0 (UJ11 pin 37)`, `A1 (UJ11 pin 40)`, `A2 (UJ11 pin 41)`, `A3 (UJ11 pin 42)` (the chip's A0-A3 are the CPU's A9-A12: the pin avoids the confusion), untested `drives`. The IWM line checks fill `lines_bad` of the same result before the walk; the walk runs only when they and bits 0-4 passed, so its `memset` loses nothing.
- **Safety** (rule 4, measured: 187 accesses, none to register 7):
  - With the lines sound, a drive is enabled only after every line and data bit is proved; for at most 20 µs; with LSTRB low; never with Q7 on. A drive acts only on an LSTRB pulse (IM III p.III-35). F is only written with no drive enabled. The newer mode's register 9 (mark) is never read and its 8-15 never written, so a chip that fell back to IWM mode meets only harmless switches.
  - **One fault enables a drive before the lines are proved**: A2 stuck low turns the first read of D into 9. The drive stays enabled until the motor-off delay ends (0.27 s in MAME, about 1 s on the IWM). It is harmless: with A2 low, registers C-F (Q6, Q7) and 7 (LSTRB high) cannot be reached, so nothing is strobed or written (measured with the prototype's monitor).
  - Selecting the "installed" sense puts CA0-CA2 at 111, the eject command's address (`floppy.cpp:3364-3366`): a board whose LSTRB line is stuck high could eject a disk while the drive is enabled. The ROM cannot see that line.

### 5.4 The clock chip (`rtc.c`)

Needs VIA1 (port B, CA2, timer 2). `ORB` and `DDRB` are read-modify-written: bits 3-7 (ADB, the VBL enable) are never changed.

```
begin:  ddr0 = DDRB; base = ORB & $F8; ORB = base | ENB | CLK; DDRB = ddr0 | $07; ORB = base | CLK
send:   per bit 7..0: ORB = base|CLK|b ; ORB = base|b ; ORB = base|CLK|b
recv:   DDRB = (ddr0 | $06) & ~$01; 8 times: ORB = base ; ORB = base|CLK ; x = x<<1 | (ORB & 1)
end:    ORB = base | ENB | CLK; DDRB = ddr0
seconds: read $81 $85 $89 $8D (low byte first), twice; again (at most 3 times) until both agree
VIA1 IFR = $01 (CA2); s0 = seconds
every 50 ms (one VIA1 T2 period of 39 168 counts, and at most 100 000 reads of T2), 24 times at most
    (1.2 s): read the seconds, look at IFR bit 0; stop when the seconds changed and CA2 fell
ticked = seconds changed (by 1 or 2); one_hz = CA2 fell
write protection on ($35, $80)                      | the one write: the final write IM III asks for
```

- **Date**: days = s / 86 400; h:m from the rest; q = days / 1461, r = days mod 1461, year = 1904 + 4q; if r ≥ 366: r −= 366, year++, then while r ≥ 365: r −= 365, year++; months with February at 29 in the first year of each four (2000 is a leap year). Range 1904 to 2040.
- **Lost**: a year before 1989 (the SE/30's year): the clock lost its time. Not a fault.
- **No answer**: neither ticked nor 1 Hz, and every read gave `$00000000` or `$FFFFFFFF`. Neither ticked nor 1 Hz with other values: the clock does not run (crystal Y1, or UK4 itself).
- Only reads before the one write: a read command garbled on a broken PB0 line could become a write of `$FF` (the chip sees PB0, an input then, as 1: `6522via.cpp:613-621`). Writing protection on first too would shield it; Fred decided one write, at the end: open for M7.

### 5.5 ADB (`adb.c`)

Needs VIA1. ORB read-modify-written (PB0-2 the clock chip, PB6 the VBL enable). Every wait bounded by VIA1 T2.

```
init:   ORB |= $30 (idle in the latch first); DDRB = (DDRB | $30) & ~$08; ACR = (ACR & ~$1C) | $0C; read SR
        PB3 must read 1, else ADB_INT_ON
talk(cmd):  ACR |= $10; SR = cmd; state = command (PB5-4 = 00)
        wait IFR bit 2 (at most 10 ms)              -> none: the controller does not answer
        read ORB: PB3 = 0: a held reply comes first: read it as below, idle, resend (at most twice)
        wait 50 us; ACR &= ~$10; read SR; state = even (01)
        up to 3 bytes: wait IFR bit 2 (10 ms); read ORB (PB3), read SR; toggle even/odd
          byte 1 with PB3 = 0: no device: go idle at once (measured: clean);
          bytes 1, 2: the reply;  byte 3 with PB3 = 0: the end;  byte 3 with PB3 = 1: ADB_ENDLESS
          a timeout at byte 2 or 3: the reply is garbled
        read SR; state = idle (11); wait 200 us
sequence: talk($2F) keyboard; talk($3F) mouse; talk($5F) address 5, empty
        (the last leaves nothing held: the controller then polls an empty address)
garbled: a reply cut short, or with byte 1's reserved bits (7, 4) set, or byte 2 (the handler) $00 or $FF.
        The address nibble is not checked: a real device may answer register 3 with a random address
        (collision detection), and bit 6 (exceptional event) may be set (Guide Table 8-15 p.322)
```

- Each wait is timed by VIA1 T2 as a difference mod 2^16, and capped at 20 000 reads of T2 as well.

- Only Talk commands: nothing moves a device's address or resets it (`macadb.cpp:736-777`).
- VIA1's ACR and DDRB go back to what they were; state idle.

### 5.6 The FPU (`fpu.S`)

```
probe:  probe_sp = SP; probe_active = 1; fmove.l %d0,%fpiar; probe_active = 0   | an exception: return -1
walk:   for n in 0..31: v = 1<<n:  fmove.l v,%fpiar ; fmove.l ~v,%fpsr ; fmove.l %fpiar,%d1 -> zero
                        v = ~(1<<n): the same                                      -> one
        then fmove.l #0,%fpsr
        (the write to FPSR puts the opposite value on D0-D31 between the write and the read:
         an open line then reads as the opposite, not as the value written. Not to an FP
         register: every arithmetic instruction, FMOVE to FPn among them, loads FPIAR with
         its own address, m68kfpu.cpp:1488)
        (the walk under probe_active too: an exception later is also -1)
math:   fmove.l #3,%fp0 ; fmul.l #7,%fp0 ; fmove.l %fp0,product          | 21
        fmovecr #0,%fp1 ; fmul.l #10000,%fp1 ; fmove.l %fp1,pi10000       | 31416 (round to nearest)
```

- FPIAR holds whatever is written: it is the one register with all 32 bits (`m68kfpu.cpp:2457`). FMOVECR is used only at `$00` (`m68kfpu.cpp:1679-1681`).
- **Registers**: `probe_fault` returns with `move.l probe_sp,%sp; rts`, so `probe_sp` is the stack pointer at entry (the return address) and `fpu_test` pushes nothing: it uses only `%d0 %d1 %a0 %a1` and the result struct (its masks are built there). A fault then returns −1 with the caller's registers intact.
- **What it proves**: the FPU's data pins D0-D31 and its handshake with the CPU. MAME cannot fault it (unverified facts 9, 10).

### 5.7 The video ROM (`vrom.c`)

Base `$FEFF E000`, 8K; every read through `probe_read8`.

```
answer: the 8K read: a bus error, or every byte the same -> NO ANSWER
data:   over the whole 8K: zero = the bits that never read 1, one = the bits that never read 0
        (any address line fault still reads real bytes, so it cannot show as a data pin)
address (data passed): for k in 0..12: A<k> has no effect when byte i and byte i ^ (1<<k) read alike
        for every i in 0..255
block (lines passed): Format $01, TestPattern $5A932BC7, Reserved $00, ByteLanes $0F at their offsets
        (section 2); else BLOCK_MISSING
checksum (block found): Length from the block (taken as $2000 when 0 or above $2000); crc over the
        Length bytes ending at +$1FFF, the CRC field (+$1FF4..$1FF7) as 0; it must equal the stored CRC
```

- Fred's real file has every data bit at 0 and at 1 somewhere, and differs between i and i ^ (1 << k), i < 256, for each k at least 184 times (checked 2026-11-21); the stand-in at every i. With the CRC field at +`$1FF4` taken as 0, the sum of Fred's file is `4F71FF1A`, as stored (checked 2026-11-21).

## 6. Report

Rows follow SCSI. Columns as before; the verdict at column 59. `pin_evidence(pos, pin, signal, what)` writes `POS pin N (SIGNAL): WHAT`.

**Sound**:

| Line | When |
|---|---|
| `Sound UE10        memory, interrupt, sample rate 22.3 kHz  ✓` | all passed (MAME and the board). Shown to 100 Hz: MAME's 22 257 Hz is 2 Hz from the 22.255 boundary of a 10 Hz display, and the measure moves by a few VIA counts from run to run (phase 2) |
| `Sound UE10        memory, interrupt, sample rate 22.3 kHz  ×` | a fault, rate measured |
| `Sound UE10        memory, interrupt, sample rate           ×` | a fault, rate not measured |
| `Sound UE10        memory, interrupt                        ✓` | rate not tested (needs VIA1) |
| `Sound UE10        memory, sample rate 22.3 kHz             ✓` | interrupt not tested (needs VIA2) |
| `Sound UE10        memory                                   ✓` | neither (both VIAs unusable: `many`), with both `not tested` lines |
| `Sound UE10        no answer                                ×` | no answer |
| `  UE10 pin 17 (D29): reads 0 whatever is written` | (`reads 1`, `does not follow writes`) |
| `  UE10 pins 17 and 18 (D29, D30) move together` | a data pair |
| `  UE10 pin 2 (A5) has no effect` | an address line (A0-A11) |
| `  not tested: address lines, interrupt, sample rate` | a data line failed |
| `  not tested: interrupt, sample rate` | an address line failed |
| `  interrupt never arrives: UE10 pin 13 to UK11 pin 19 (CB1)` | the half-empty point with no VIA2 flag (VIA2 CB1 pin 19: Schematic 5/10) |
| `  plays no sample: check its clock, UE10 pin 14 (C16M)` | no half-empty point; then `  not tested: interrupt, sample rate` |
| `  sample rate 25.1 kHz, expected 22.3 kHz` | outside ±5% |
| `  not tested: sample rate, needs VIA1` / `  not tested: interrupt, needs VIA2` | |
| `  tone played: if none was heard, check UB10, UB11, J11` | the tone was played |

**SWIM**:

| Line | When |
|---|---|
| `SWIM UJ11         registers, drives on J8 and J6           ✓` | all passed, two drives |
| `SWIM UJ11         registers, drive on J8, none on J6       ✓` | (`drive on J6, none on J8`) |
| `SWIM UJ11         registers, no drive on J8 or J6          ✓` | |
| `SWIM UJ11         registers, drives                        ×` | a fault |
| `SWIM UJ11         registers                                ✓` + `  not tested: drives, needs VIA1` | |
| `SWIM UJ11         no answer                                ×` | |
| `  register line A2 (UJ11 pin 41) has no effect` | (`A1 (UJ11 pin 40)`, `A3 (UJ11 pin 42)` likewise); then `  not tested: data lines, drives`. A0 stuck low, or a chip that reads 0 always, shows as `register line A0 (UJ11 pin 37)` or `no answer`: the reads cannot tell them apart |
| `  data bit N …` | as the walk's; then `  not tested: drives` |
| `  UJ11 does not switch to its newer mode: the chip itself` | SWIM_NO_MODE; then `  not tested: drives` |

**Clock chip**:

| Line | When |
|---|---|
| `Clock chip UK4    1 Hz, seconds, 2026-11-21 14:05          ✓` | all passed |
| `Clock chip UK4    1 Hz, seconds, 2040-02-06 06:28          ×` | a fault (the date as read) |
| `Clock chip UK4    no answer                                ×` | neither the 1 Hz nor the seconds, every read `$00000000` or `$FFFFFFFF` |
| `  the clock does not run: crystal Y1 or UK4` | neither, with other values read |
| `Clock chip UK4    not tested: needs VIA1                   –` | |
| `  seconds do not advance: UK4 pins 5-7 to VIA1 UK12` | CA2 fell, the seconds did not change |
| `  1 Hz never reaches VIA1: UK4 pin 1 to UK12 pin 43 (CA2)` | the seconds changed, CA2 did not fall |
| `  date lost: battery BT1 may be flat` | a year before 1989; not a fault |

**ADB**:

| Line | When |
|---|---|
| `ADB UL11          controller, keyboard, mouse              ✓` | both answered |
| `ADB UL11          controller, no keyboard, mouse           ✓` | (`keyboard, no mouse`; `no keyboard or mouse`) |
| `ADB UL11          controller                               ×` | a fault |
| `ADB UL11          no answer                                ×` | no byte within 10 ms; with `  check UL11 and its lines to VIA1 UK12 (CB1, CB2)` (step 4 never used VIA1's shift register) |
| `ADB UL11          not tested: needs VIA1                   –` | |
| `  interrupt to VIA1 PB3 stays on` | ADB_INT_ON; then `  not tested: keyboard, mouse` |
| `  reply never ends: interrupt to VIA1 PB3 stays off` | ADB_ENDLESS |
| `  keyboard's reply garbled: UL11 to VIA1 CB2` | (`mouse's`) |

**FPU**:

| Line | When |
|---|---|
| `FPU UI5           registers, arithmetic                    ✓` | all passed |
| `FPU UI5           registers, arithmetic                    ×` | a fault |
| `FPU UI5           no answer                                ×` | an exception during the probe |
| `  UI5 pin 66 (D5): reads 0 whatever is written` | (`reads 1`, `does not follow writes`) |
| `  arithmetic wrong: 3 x 7 gave 22` | (`pi x 10000 gave N`) |

**Video ROM**:

| Line | When |
|---|---|
| `Video ROM UK6     checksum 4F71FF1A                        ✓` | passed (the stand-in shows its own) |
| `Video ROM UK6     checksum 1234ABCD                        ×` | the checksum differs |
| `Video ROM UK6     checksum                                 ×` | a line fault |
| `Video ROM UK6     no answer                                ×` | |
| `  UK6 pin 17 (D29): always reads 0` | (`always reads 1`); then `  not tested: address lines, checksum` |
| `  UK6 pin 7 (A3) has no effect` | then `  not tested: checksum` |
| `  no identification block at its end: UK6 is damaged` | BLOCK_MISSING |
| `  checksum 1234ABCD, stored 4F71FF1A: UK6 is damaged` | |

- The tone's line moves under the sound line: the summary row has no room for it beside the count (Q11 said the summary).
- At most 5 pin lines per chip, then `and K more pins` (as main RAM's cap).
- Longest lines: the sound's found text, 40 columns (58 with the name); `  interrupt never arrives: UE10 pin 13 to UK11 pin 19 (CB1)`, 59 with its indent.
- A fault on any chip counts 1. Not a fault: a missing drive, keyboard or mouse; a lost date.

## 7. Proved Before Used

| Test | Uses | Proved by |
|---|---|---|
| Sound memory, registers | the chip | nothing (probes) |
| Sound interrupt | VIA2's CB1 flag | step 4 (VIA2) |
| Sound rate | VIA1's timer 2 | step 4 |
| SWIM registers | the chip | nothing (probes) |
| Drives | VIA1 PA5 (SEL), the SWIM's lines | step 4 (VIA1's registers and data lines; PA5 itself is never exercised there); the SWIM test just before |
| Clock chip | VIA1 port B, CA2, timer 2 | step 4: the registers, data lines and timer 2; port B's pins and CA2 are first used here, so their faults show on the clock line |
| ADB | VIA1 port B, SR, CB1, CB2, timer 2 | step 4: the registers, data lines and timer 2; the shift register and CB1/CB2 are first used here, so `no answer` names them with UL11 |
| FPU | the CPU's coprocessor interface, D0-D31 | step 1 (CPU); main RAM proved D0-D31 at the bus |
| Video ROM | the chip | nothing (probes) |

Rule 4 (SPEC.md, as changed): nothing written to a floppy (no LSTRB, no write mode, a drive enabled for microseconds, or up to 1 s with A2 stuck low; a board with LSTRB stuck high could eject a disk: the ROM cannot see that line); the clock chip's time and settings untouched (only write protection on, once, at the end); ADB Talk commands only.

## 8. Build

- `CSRCS` gains `sound.c swim.c rtc.c adb.c vrom.c`; `SRCS` gains `fpu.S`, with `-Wa,-m68882` for it alone.
- **`apple/`** (ignored by git) holds Fred's `342s0440-b.bin` and `se30vrom.uk6`. `make roms` copies the ADB firmware from `apple/` (or `ADBROM=`); without it, `make test` stops: `make: MAME runs the ADB controller's own firmware: put 342s0440-b.bin in apple/`. Every case shows the ADB line, so no case can run without it. `make run` still works with zeros (ADB `no answer`).
- **The stand-in**: `tools/vrom.py OUT` writes 8K: byte i = `(i × $9D + (i >> 8) × $5B + $11) & $FF` for i < `$1FEC`, then the block (DirectoryOffset `$00FFFFEC`, Length `$2000`, its CRC, revision 1, format 1, the test pattern, 0, `$0F`). `make roms` writes it as `build/roms/macse30/se30vrom.uk6`; `VROM=` replaces it.
- **`build/roms-real/macse30/`**: the image, the ADB firmware and `apple/se30vrom.uk6`, when that file exists: for the `vrom-real` case.

## 9. Tests

**Bench** (`tools/bench.py`):

- `SECONDS`: twice the emulated time to the summary, measured once the clock chip and the tone are in (the count changes on the whole second, so the clock's wait ends on 2 s or 3 s); 4 until then.
- Every case runs with `TZ=UTC` and `-rtc 20261121140500`; a case's `rtc: YYYYMMDDhhmmss` line replaces it.
- A case's `mame: OPTIONS` line adds MAME options (shell words: `mame: -fdc:1 ""`).
- A case's `vrom: real` line uses `build/roms-real`; the case is skipped, and said so, when `apple/se30vrom.uk6` is absent.
- `{VCRC}`: the stand-in's stored CRC; `{VCRC_RD}`: the CRC the ROM computes with the case's `vrom_flip` applied.

**New faults** (`tests/bench.lua`; read taps put the byte on every lane, as M4's):

| Function | Tap | Change |
|---|---|---|
| `asc_stuck(bit, x)` | read, `$50F1 4000`-`$50F1 4807` | data bit forced |
| `asc_silent(x)` | read, the same | every byte x |
| `asc_alias(line)` | read, RAM `$000`-`$7FF` | an address with bit `line` set reads the one without (guarded) |
| `asc_stopped()` | read, `$50F1 4804`-`$50F1 4807` | `$804` bits 0-3 read 0 |
| `via_hide(v, reg, mask)` | read, one VIA register | the bits of mask read 0 |
| `via_force(v, reg, bit, x)` | read, one VIA register | a bit forced |
| `via_xor(v, reg, x)` | read, one VIA register | xor x |
| `adb_absent(addr)` | write, VIA1 SR (records the command); read, VIA1 ORB | PB3 reads 0 in the even state after a Talk to addr |
| `swim_stuck(bit, x)`, `swim_silent(x)` | read, `$50F1 6000`-`$50F1 7FFF` | as the SCC's |
| `swim_alias(line)` | read and write, the SWIM | a model of the IWM switches (Q6, Q7, mode, enable): an access with bit `line` of the register clear acts as the one with it set, the line stuck high (from the prototype, `run/f_alias_2_1`) |
| `vrom_stuck(bit, x)`, `vrom_silent(x)` | read, `$FEFF E000`-`$FEFF FFFF` | as above |
| `vrom_alias(line)` | read, the same | guarded re-read without bit `line` |
| `vrom_flip(off, bit)` | read, one byte | a bit flipped |

**Cases** (every case: title `SE/30 DIAG 0.5`; in `clean` the six lines and the tone line on rows 11 to 17):

| Case | Faults | Shows |
|---|---|---|
| `clean` | none | 11 `Sound UE10        memory, interrupt, sample rate 22.3 kHz  ✓`, `  tone played: if none was heard, check UB10, UB11, J11`, `SWIM UJ11         registers, drives on J8 and J6           ✓`, `Clock chip UK4    1 Hz, seconds, 2026-11-21 14:05          ✓`, `ADB UL11          controller, keyboard, mouse              ✓`, `FPU UI5           registers, arithmetic                    ✓`, `Video ROM UK6     checksum {VCRC}                          ✓` |
| `sound-d29` | `asc_stuck(5, 0)` | Sound × `memory, interrupt, sample rate`; `UE10 pin 17 (D29): reads 0 whatever is written`; `not tested: address lines, interrupt, sample rate` |
| `sound-a5` | `asc_alias(5)` | Sound ×; `UE10 pin 2 (A5) has no effect`; `not tested: interrupt, sample rate` |
| `sound-silent` | `asc_silent(0xFF)` | `Sound UE10        no answer ×` |
| `sound-irq` | `via_hide(2, 13, 0x10)` | Sound × with the rate; `interrupt never arrives: UE10 pin 13 to UK11 pin 19 (CB1)` |
| `sound-stopped` | `asc_stopped()` | Sound ×; `plays no sample: check its clock, UE10 pin 14 (C16M)`; `not tested: interrupt, sample rate` |
| `swim-stuck` | `swim_stuck(3, 0)` | SWIM ×; `data bit 3 reads 0 whatever is written`; `not tested: drives` |
| `swim-silent` | `swim_silent(0xFF)` | `SWIM UJ11         no answer ×` |
| `swim-a2` | `swim_alias(2)` (A2 stuck high: L3 reads 8 as C) | SWIM ×; `register line A2 (UJ11 pin 41) has no effect`; `not tested: data lines, drives` |
| `swim-no-j6` | `mame: -fdc:1 ""` | `SWIM UJ11         registers, drive on J8, none on J6 ✓` |
| `rtc-data` | `via_force(1, 0, 0, 1)` (PB0 reads 1) | Clock chip × `1 Hz, seconds, 2040-02-06 06:28`; `seconds do not advance: UK4 pins 5-7 to VIA1 UK12` |
| `rtc-1hz` | `via_hide(1, 13, 0x01)` | Clock chip ×; `1 Hz never reaches VIA1: UK4 pin 1 to UK12 pin 43 (CA2)` |
| `rtc-battery` | `rtc: 20400206062816` | `Clock chip UK4    1 Hz, seconds, 1904-01-01 00:00 ✓`; `date lost: battery BT1 may be flat` |
| `adb-dead` | `via_hide(1, 13, 0x04)` | `ADB UL11          no answer ×`; `check UL11 and its lines to VIA1 UK12 (CB1, CB2)` |
| `adb-no-keyboard` | `adb_absent(2)` | `ADB UL11          controller, no keyboard, mouse ✓` |
| `adb-garbled` | `via_xor(1, 10, 0x01)` (handlers read `$00`) | ADB ×; `keyboard's reply garbled: UL11 to VIA1 CB2`; `mouse's reply garbled: UL11 to VIA1 CB2` |
| `adb-int-on` | `via_force(1, 0, 3, 0)` | ADB × `controller`; `interrupt to VIA1 PB3 stays on`; `not tested: keyboard, mouse` |
| `vrom-d29` | `vrom_stuck(5, 0)` | Video ROM × `checksum`; `UK6 pin 17 (D29): always reads 0`; `not tested: address lines, checksum` |
| `vrom-a3` | `vrom_alias(3)` | Video ROM ×; `UK6 pin 7 (A3) has no effect`; `not tested: checksum` |
| `vrom-cell` | `vrom_flip(0x100, 2)` | Video ROM × `checksum {VCRC_RD}`; `checksum {VCRC_RD}, stored {VCRC}: UK6 is damaged` |
| `vrom-silent` | `vrom_silent(0)` | `Video ROM UK6     no answer ×` |
| `vrom-real` | `vrom: real` | `Video ROM UK6     checksum 4F71FF1A ✓` |
| earlier cases | as before | title 0.5; the six lines of `clean` after their last row (not the video RAM cases nor `exception`). Where VIA1 cannot be used (`via1-stuck-0`, `via1-invert`, `via1-rs0`, `many`): Sound `memory, interrupt` with `not tested: sample rate, needs VIA1`; SWIM `registers` with `not tested: drives, needs VIA1`; Clock chip and ADB `not tested: needs VIA1 –`. Where VIA2 cannot be used (`via2-*` that fail its lines): Sound `memory, sample rate 22.3 kHz` with `not tested: interrupt, needs VIA2`. In `many` (neither VIA): Sound `memory` with both `not tested` lines |

**Not injected, and why**:

- **The FPU**: inside MAME's CPU, off the bus: no tap reaches it. Its lines are checked at the board (unverified facts 9, 10).
- **A wrong sample rate**: the chip's rate is fixed in MAME, and a tap cannot slow it; the two-point measure cancels a delayed flag. `plays no sample` is injected.
- **A sound data pair, an FPU data line, `does not switch modes`, `reply never ends`**: the code paths of the other chips' pairs and of `adb-int-on`; no case of their own.
- **A drive's motor or LSTRB**: never driven, nothing to show.

**For the real SE/30**, rows M5 adds to SPEC.md:

| What | Look at | What each outcome means |
|---|---|---|
| The tone (unverified fact 3) | Listen at power on, with the speaker, then headphones on J1. | A short beep, no click: as designed. Nothing: UB10, UB11, the speaker. A click: soften the start. |
| The sound chip's memory and registers (fact 1) | The sound line on the healthy board. | ✓: as designed. A pin line on the healthy board: the real ASC keeps less than MAME's; change the test. |
| The sample rate (fact 2) | The sound line. | `22.3 kHz`: as the Guide (22.255 kHz). `22.1`: the chip runs from Y3 (22.05 kHz). |
| The SWIM's registers (fact 4) | The SWIM line. | ✓: as designed. A line fault on the healthy board: the real chip's status or setup differs. |
| The drives (facts 5, 6) | A board with its internal drive, nothing on J6, a disk in the drive. | `drive on J8, none on J6`, no sound from the drive, the disk unchanged: as designed. `drives on J8 and J6`: J6's sense has no pull-up; "no drive" cannot be trusted there. |
| The clock chip (fact 7) | The clock line. | The right date and time: as designed. A date in 2040 or 1904 on a board whose clock is set: the edge is wrong. |
| Write protection | Boot the stock ROM afterwards: the date and the Control Panel settings. | Unchanged: as designed. |
| The names on the board | J8, J6, J11, J1, BT1, Y1, UB10, UB11 printed where the screen says. | Printed: as the screen says. Not: name them as printed. |
| ADB (fact 8) | The ADB line, keyboard and mouse plugged in. | `controller, keyboard, mouse`: as designed. `no answer` or garbled on the healthy board: the timing; lengthen the waits. |
| The FPU (facts 9, 10) | The FPU line; if UI5 is socketed, a run without it. | ✓, then `no answer` without it: as designed. A hang without it: the glue gives no bus error; the test needs a timeout of its own. |
| The video ROM's address (fact 11) | The video ROM line. | `checksum 4F71FF1A`: as designed. `no answer`: the board decodes it elsewhere. |
