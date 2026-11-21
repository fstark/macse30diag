# M4 SCC and SCSI — Detailed Design

Implements the specification in [SCC_SCSI.md](SCC_SCSI.md), within the ladder and rules of [SPEC.md](../SPEC.md) and the conventions of [STYLE.md](../STYLE.md), the user first ([AGENTS.md](../../AGENTS.md)).

---

## 1. Files

```
src/
  diag.h       struct chip: access through rd/wr functions, per-bit walk registers, line names
  walk.c       the walk through c->rd and c->wr; register line names; per-chip line checks
  via.c        the VIA entries in the new form (same tests, same screen)
  scc.c   new  the SCC entry, its reset, D/C check, clock, interrupt, loopback, report
  scsi.c  new  the SCSI entry, its bus test, report
  main.c       SCC reset first; then VIAs, Main RAM, SCC, SCSI
  report.S     title 0.4
tests/bench.lua  + scc_* and scsi_* faults
tests/cases/     + the M4 cases; every earlier case gets title 0.4 and the two new lines
```

- **One walk** (`walk.c`): the register walk of M2 reaches a chip only through `c->rd(c, reg)` and `c->wr(c, reg, v)`, so that the SCC's indirect registers and the SCSI chip's spacing need no other walk. Each access goes through the probes, so a bus error anywhere in the walk is NO ANSWER.
- **What only a chip needs** is its `extra`: VIA timers and interrupt (M2), SCC clock, interrupt and loopback, SCSI bus.

## 2. Hardware Used

MAME citations are tag `mame0289`: `macii.cpp` is `src/mame/apple/macii.cpp`, `z80scc.cpp` is `src/devices/machine/z80scc.cpp`, `ncr5380.cpp` is `src/devices/machine/ncr5380.cpp`. "NCR" is the NCR SP-1051 manual by printed page; "Guide" the *Guide to the Macintosh Family Hardware*, 2nd ed., by printed page; "Schematic" the redraw of Apple drawing 050-0253-01.

| What | Value | Source |
|---|---|---|
| SCC address | `$5000 4000`-`$5000 5FFF`, mirrored to `$50F0 4000` (used). Byte address bit 1: channel (1 = A), bit 2: data (1) or control (0): +0 B control, +2 A control, +4 B data, +6 A data. Reads and writes at the same addresses; byte accesses at even addresses | `macii.cpp:900`, `384-390`; `z80scc.cpp:903-941`; Guide Fig 1-26 p.41 |
| SCC registers | WR0 points at the next register (one pointer for both channels; `0x08 \| n` points at 8+n); the pointer resets after one control access; data-port accesses leave it. RR12/RR13 read back WR12/WR13 per channel; RR2 on channel A reads back WR2 | `z80scc.cpp:1472`, `1616-1628`, `1723`, `1748-1758`, `2313-2338` |
| SCC reset | WR9 = `0xC0`: a full reset; MIE off, BRG off (WR14 `0x30`), WR5 0 (transmitter off, RTS and DTR off) | `z80scc.cpp:507-516`, `1138-1158`, `2031-2050` |
| SCC clocks | MAME: PCLK 7.8336 MHz, RTxC 3.6864 MHz. Board: PCLK and RTxC B 3.672 MHz; RTxC A gated by VIA1 PA3. The ROM uses channel B with RTxC | `macii.cpp:944-945`; Guide Fig 10-5 p.369, p.362 |
| SCC timer | the baud-rate generator counts its clock; it reaches zero every TC + 2 clocks, and each zero count raises an external/status interrupt (WR15 bit 1, WR1 bit 0) with MIE set; RR3 bit 0 is channel B's; WR0 `0x10` clears it | `z80scc.cpp:744`, `787`, `802-811`, `1173-1177`, `2815-2845` |
| SCC interrupt | level 4, autovector 28, above VIA2 and VIA1 | Guide Table 3-5 p.101; `macii.cpp:239-241` |
| SCC loopback | WR14 bit 4: the transmitted bits are fed to the receiver | `z80scc.cpp:1205-1206`, `2251` |
| Serial pins | /RTS enables the TxD line driver (26LS30); /DTR drives HSKo; /TRxC is tied to /CTS and a receiver output: WR11 bit 2 must stay 0 | Guide Fig 10-5 p.369 |
| SCSI address | register n at `$5001 0000 + n × $10`, mirrored to `$50F1 0000` (used); bytes at even addresses; pseudo-DMA at `+$200` up and `$5000 6000` (never touched) | `macii.cpp:308-312`, `363-369`, `901-904`; `macscsi.cpp:196`, `297` |
| SCSI registers | 0: read the bus data (CSD), write the output data (ODR, driven only with ICR bit 0); 1: ICR (bits 0-4, 7 assert data, ATN, SEL, BSY, ACK, RST); 2: MR (bit 0 arbitrate, 1 DMA, 6 target mode); 3: TCR (drives I/O, C/D, MSG, REQ only in target mode); 4: read bus status (CSBS: RST, BSY, REQ, MSG, C/D, I/O, SEL, DBP), write select enable; 5: bus and status (ATN bit 1, ACK bit 0); 7: read clears interrupts | NCR pp.10-17; `ncr5380.cpp:266-507` |
| SCSI data bus | the chip drives it in initiator mode only with I/O false and TCR's phase equal to the bus phase: TCR = 0 on an idle bus | `ncr5380.cpp:784`; NCR p.24 |
| SCSI RST | ICR `0x80` resets the chip's registers and asserts RST; CSBS bit 7 reads it | `ncr5380.cpp:128`, `324-333`, `431` |
| SCSI termination | none on the logic board; the internal drive or a terminator plug. An undriven, unterminated line floats; only RST has an internal pull-up | Schematic sheet "SWIM & SCSI"; Guide pp.377-378; NCR p.54 |
| SCSI connector | DB-25 (J4) pins: REQ 1, MSG 2, I/O 3, RST 4, ACK 5, BSY 6, DB0 8, DB3 10, DB5 11, DB6 12, DB7 13, C/D 15, ATN 17, SEL 19, DB1 21, DB2 22, DB4 23 | Schematic; Guide p.378 |
| MAME's SCSI bus | a hard disk at ID 0 with no image (ID −1, never selected) and a fixed CD-ROM at ID 3; they watch only SEL, BSY and RST | `macii.cpp:961-964`; `hd.cpp:53-54`; `nscsi_hle.cpp:89`, `107-126` |
| Selection | a target is selected only by SEL with its ID bit on the data bus and BSY false | NCR p.19 |
| Positions | SCC UG12, SCSI UI12 | Schematic; board photo 820-0260-10 |

**Unverified facts**:

1. **The SCC's and the SCSI chip's real addresses and spacing** (the Guide gives the SCC's range, not its layout, and not the SCSI spacing). *Check*: M7, both lines not `no answer`.
2. **The SCSI chip's reads of registers never written** (register 6, input data, as the reference for A2: 5.3). *Check*: M7, no `register line A2` on the healthy board.
3. **The serial port's line driver stays off while the chip loops back** (RTS off gates it). *Check*: M7, with a serial device or a meter on the modem port's TxD during the test: nothing.
4. **A drive on the bus notices nothing but the reset.** *Check*: M7, a board with its drive; it boots normally after.
5. **What an unterminated bus reads on a real board**: floating, so at random. *Check*: M7, a board with nothing on SCSI.
6. **The Z8530's recovery time** between two accesses, a few PCLK cycles: the ROM waits about 4 µs. *Check*: the Z8530 datasheet, by page; M7, the SCC line on the healthy board.
7. **`J4` printed on the board** next to the DB-25. *Check*: M7, a look at the board.

## 3. Memory Layout

Unchanged. `scc.c` and `scsi.c` keep their results in `.bss` (`struct result`, extended in 4).

## 4. Conventions and Interfaces

```c
/* diag.h: struct chip, as of M4 */
struct chip {
    void (*extra)(const struct chip *, struct result *);   /* first: the case exception taps it */
    const char *name, *position;                           /* "SCC", "UG12" */
    int  (*rd)(const struct chip *, unsigned reg);          /* the byte, or -1 on a bus error */
    int  (*wr)(const struct chip *, unsigned reg, uint8_t v);  /* 0, or -1 */
    void (*found)(const struct chip *, const struct result *, char *out);  /* what was found */
    void (*more)(const struct chip *, const struct result *);  /* its own evidence lines */
    uint8_t (*line_check)(const struct chip *);            /* more register lines, or 0 */
    uint32_t base;
    uint16_t stride;
    uint8_t  level;
    uint8_t  walk_reg[8];       /* the register that holds data bit n */
    uint8_t  walk_mask[8];      /* the bits walk_reg[n] may hold: the walk writes only these */
    uint8_t  far_reg;           /* takes the opposite value: write-only or harmless */
    uint8_t  probe_bits;        /* two bits: does it answer */
    uint8_t  nset, nlines, nundo;
    struct { uint8_t reg, value; } set[3];
    struct { uint8_t line, a, b; } lines[5];
    struct { uint8_t reg, value; } undo[2];          /* in order */
    const char *line_names[4];                       /* "RS0".. / "A/B", "D/C" / "A0".. */
    const char *untested;                            /* "timers, interrupt" / "clock, interrupt, loopback" / "bus lines" */
};
```

- `walk_reg[n]` and `walk_mask[n]`: the data walk writes `1 << n` and then `walk_mask & ~(1 << n)`, both into `walk_reg[n]`, each time with the complement to `far_reg`. VIA: register 6, mask `0xFF`, for every bit, so M2's walk is unchanged.
- **The walk writes 0 to a register before it moves on to another** (and to the last one at the end), so two registers never hold walk values at once: on the SCSI chip, target mode (MR bit 6) is then only ever on with TCR at 0.
- **The pair search writes only within `walk_mask[m]`** and skips any n outside it: M2's `~bit` would set the SCSI chip's arbitration and DMA bits.
- `found` and `more`: each chip's found text and its own evidence lines; `walk.c` draws the register and data lines and `not tested: data lines, <untested>` (after a register line fault) or `not tested: <untested>` (after a data line fault).
- `probe_bits`: the two bits of the "does it answer" check (VIA `0x28`, as M2), written to `walk_reg` of their lowest bit.
- Register lines are named as on the chip: VIA `RS0`-`RS3`, SCC `A/B`, `D/C`, SCSI `A0`-`A2`. The evidence line becomes `register line A/B has no effect`.
- `struct result` gains the SCC's and SCSI's findings: the clock (in 10 kHz units), why the clock, interrupt or loopback failed, the bytes sent and got, and for SCSI the lines on when idle, the lines that stay off, the pairs, and whether the bus is terminated.

## 5. Routines

### 5.1 Order (`main.c`)

```
scc_reset()                                  | first: no stray SCC interrupt in the VIA tests
VIAs (M2), Main RAM (M3)
walk(scc) ; scc.extra ; chip_report(scc)      | report as soon as each is tested
walk(scsi) ; scsi.extra ; chip_report(scsi)
summary
```

### 5.2 The SCC (`scc.c`)

`rd(c, reg)` and `wr(c, reg, v)` take `reg` as channel × 16 + register (channel A = 16). For a register n other than 0: write WR0 = `n` (or `0x08 | (n - 8)`), then read or write the control port. Every access through the probes, and each followed by a wait of about 4 µs (`busy_loop`): the Z8530 needs a recovery time of a few PCLK cycles between accesses, which MAME does not model (unverified fact 6).

- **Reset**: one read of channel A's control port (the pointer is undefined at power on: a control read sets it back to 0), then `wr(A, 9, 0xC0)`, with the probes: a chip that does not answer is left to the walk.
- **Walk**: data bit n in WR12 of channel A (`walk_mask 0xFF`), the opposite to WR13 of channel A. Probe bits `0x28`. Register lines:
  - A/B: `set` WR12 A = `0x28`, WR12 B = `0x88`; `lines` {A/B, 12 A, 12 B}.
  - D/C (`line_check`): read RR12 A plainly; then point channel A at register 12, read A's data port, then read A's control port: it must read the same as the plain read. If D/C is stuck at control, the data read took the pointer and the control read gives RR0; if stuck at data, the pointer never went in. Comparing with the plain read, not with `0x28`, keeps a data line fault from showing as D/C.
  - In this walk the pointer write is the last thing on the bus before each read, so an open data line reads as stuck at the pointer's bit, never as `does not follow writes`.
  - `undo`: none needed (WR12 is harmless with the timer off).
- **Clock** (needs VIA1's timer 2: VIA1 answered, its register and data lines passed, and its timer 2 counts; otherwise the line says `not tested: clock, needs VIA1` and the clock is left out of the found text), on channel B with RTxC:

  ```
  WR12/13 B = 7342 (TC: 0x1CAE) ; WR14 B = 0x00 ; WR15 B = 0x02 ; WR1 B = 0x01 ; WR9 = 0x08 (MIE; CPU masked)
  WR14 B = 0x01                                  | the timer runs: a tick every 7344 clocks, 2 ms
  wait for the 1st tick (RR3 A bit 0), clear it (WR0 B = 0x10), read VIA1 T2
  count 20 more ticks, each cleared, adding up VIA1 T2's differences in 32 bits: n VIA counts
  clock = 7344 × 20 × 783.36 kHz / n             | in 100 Hz units: 146880 × 7834 / n, shown to 10 kHz
  ```

  Each wait is bounded by VIA1's timer: at most 8 ms a tick (four times the expected 2 ms). Adding the per-tick differences keeps a slow clock from wrapping the 16-bit timer. The value is rounded to 10 kHz: MAME's timer runs at a whole number of Hz (3 686 400 / 7344 = 501 Hz), so `clean` reads `3.68 MHz`. The TC's bytes (`0x1C`, `0xAE`) are written to B's control port and are no pointer or command value the ROM writes there, so a case can change one alone.
- **Clock check**: within ±5% of 3.672 MHz (3.49 to 3.86); MAME's 3.6864 MHz reads `3.69 MHz`.
- **Interrupt**: the timer still running (started here if the clock was not measured), WR9 = `0x0A` through channel A's control port (MIE, and no vector: the 68030 autovectors), `irq_levels` cleared, `set_ipl(0)` (the VIAs' interrupt enables are off), wait for level 4 for at most 2 000 reads of RR0 B, `set_ipl(7)`. Then WR15 B = 0, WR14 B = 0, WR0 B = `0x10`, WR9 = 0. WR9 is always written through channel A.
  - Outcomes as the VIAs': never arrives, or arrives at another level (the lowest seen).
  - WR9's value differs from the clock's (`0x0A`, not `0x08`) so that a case can break this write alone.
- **Loopback**, on channel B, after the interrupt:

  ```
  WR4 B = 0x44 (x16, 1 stop, no parity) ; WR3 B = 0xC0 ; WR5 B = 0x60 (8 bits, Tx off, RTS off, DTR off)
  WR11 B = 0x50 (Rx and Tx clocks from the timer; /TRxC an input)
  WR12/13 B = 10 (TC: 3.672 MHz / 2 / 12 / 16 ≈ 9600 bit/s) ; WR14 B = 0x11 (loopback, timer on)
  WR3 B = 0xC1 (Rx on) ; WR5 B = 0x68 (Tx on, RTS still off)
  for b in 0x55, 0xAA, 0x00, 0xFF:
      wait Tx empty (RR0 bit 2), write b to B's data port
      wait a byte (RR0 bit 0), read it            | each wait at most 5 000 reads of RR0 B (> 10 ms)
  WR5 B = 0x60 ; WR3 B = 0xC0 ; WR14 B = 0x00     | everything off, RTS and DTR never set
  ```

  The first wrong or missing byte gives the line; the rest are not sent.
- **Not tested**: after a register line fault, `not tested: data lines, clock, interrupt, loopback`; after a data line fault, `not tested: clock, interrupt, loopback`. If the timer never ticks: `not tested: interrupt, loopback`.

### 5.3 The SCSI chip (`scsi.c`)

`rd`/`wr`: register n at `base + n × 0x10`, through the probes. Never written: ICR except as below, registers 5 to 7, the pseudo-DMA addresses.

- **Walk**: data bits 0-1 in TCR (register 3, mask `0x0F`: initiator mode, drives nothing); bits 2-7 in MR (register 2, mask `0xFC`: never DMA, never arbitrate). TCR is set back to 0 before MR is walked, so bit 6, target mode, is only on with TCR and ICR at 0: nothing is driven. The opposite goes to ODR (register 0: stored, not driven, ICR being 0). Probe bits `0x84` in MR (block mode and monitor busy: harmless).
- **Register lines** (A0-A2, the chip's register select):
  - `set` MR = `0x84`, TCR = `0x05`; ICR stays 0.
  - `lines`: A0 {2, 3} (MR, TCR); A1 {1, 3} (ICR 0, TCR `0x05`); A2 {2, 6} (MR, and register 6, input data, never written: unverified fact 2).
  - `undo`: MR = 0, TCR = 0.
- **Bus**, after the walk passed:

  ```
  ICR = 0, MR = 0, TCR = 0, select enable (4) = 0
  idle: read CSD, CSBS & 0xFE, BSR & 0x03 8 times: a line on in any read is "on with nothing driving it"
      (CSBS bit 0 is parity, BSR bit 3 phase match: both left out)
  RST: ICR = 0x80; hold 50 µs; CSBS bit 7 must read 1; ICR = 0; read register 7
      (the chip's registers are reset too; RST raises its interrupt, which this read clears)
  data lines DB0-DB7: ODR = 1 << n, ICR = 0x01; CSD bit n must read 1; on a terminated bus no other; ICR = 0
  ATN, SEL, BSY, ACK: ICR = that bit alone; read back (BSR bit 1, CSBS bit 1, CSBS bit 6, BSR bit 0); ICR = 0
  I/O, C/D, MSG, REQ: MR = 0x40 (target); TCR = that bit; CSBS bits 2, 3, 4, 5; TCR = 0; MR = 0
  each line: drive it, wait about 10 µs (bus settle), read, release, wait 10 µs
  ODR = 0 after the data lines; read register 7 at the end (clears the chip's flags)
  ```

  - **Safety**: SEL is asserted only with the data bus released (ICR bit 0 clear, ODR 0); the data bus only with SEL released; I/O only in target mode, with SEL released; select enable stays 0; arbitration and DMA never set. **SEL is not tested if any data line was on in the idle reads**: a data line stuck on plus SEL would be a selection. No device can be selected or reselected; RST is pulsed once per run (once per pass from M6).
  - **Terminated** means no line was on in the idle reads. Then, for each line driven, any other line on is a short (reported once per pair, lower first). Not terminated: only "can be driven" is checked.
- **Not tested** after a register or data line failed: `not tested: bus lines`.

## 6. Report

Rows follow Main RAM. Columns as before; the verdict glyph at column 59.

**SCC**:

| Line | When |
|---|---|
| `SCC UG12          registers, interrupt, clock 3.67 MHz     ✓` | all passed |
| `SCC UG12          registers, interrupt, clock 3.12 MHz     ×` | a fault, clock measured |
| `SCC UG12          registers, interrupt, loopback           ✓` | the clock not tested (needs VIA1), the rest passed |
| `SCC UG12          registers, interrupt, clock, loopback    ×` | a fault, clock not measured |
| `SCC UG12          no answer                                ×` | no answer |
| `  register line A/B has no effect` | (`D/C`) |
| `  data bit N …` | as the VIAs' (M2) |
| `  not tested: data lines, clock, interrupt, loopback` | a register line failed |
| `  not tested: clock, interrupt, loopback` | a data line failed |
| `  clock 3.12 MHz, expected 3.67 MHz` | outside ±5% |
| `  clock: its timer never ticks` | no tick within 8 ms; then `  not tested: interrupt, loopback` |
| `  not tested: clock, needs VIA1` | VIA1's timer 2 cannot be used |
| `  interrupt never arrives` / `  interrupt arrives at level N, expected 4` | 5.2 |
| `  loopback: nothing comes back` | no byte within 10 ms |
| `  loopback: sent $55, came back $54` | a byte wrong (hex) |

**SCSI**:

| Line | When |
|---|---|
| `SCSI UI12         registers, bus lines                     ✓` | terminated, all passed |
| `SCSI UI12         registers, bus lines driven              ✓` | not terminated, every line driven |
| `SCSI UI12         registers, bus lines                     ×` | a fault (`driven` when not terminated) |
| `SCSI UI12         no answer                                ×` | no answer |
| `  register line A1 has no effect` | (`A0`, `A2`) |
| `  data bit N …` | as the VIAs' |
| `  not tested: data lines, bus lines` | a register line failed |
| `  not tested: bus lines` | a data line failed |
| `  bus line DB3 (J4 pin 10): stays off when driven` | driven, reads off |
| `  bus lines DB3 and DB4 move together (J4 pins 10, 23)` | terminated: a short |
| `  bus lines on, nothing driving them: BSY, DB3, DB4` | the idle reads: up to 3 names; more: the first 2 and `and K more` (`BSY, DB3 and 9 more`); one: `bus line on, nothing driving it: BSY` |
| `  plug in a drive or a terminator: if they stay on, they` | with the line above |
| `  are stuck on; then the shorts are tested too` | with the line above |

- Line names as the SCSI standard and the connector: `DB0`-`DB7`, `ATN`, `SEL`, `BSY`, `ACK`, `RST`, `I/O`, `C/D`, `MSG`, `REQ`, each with its DB-25 pin.
- At most 6 `stays off` or pair lines, then `and K more bus lines fail`.
- The longest lines: the pair, 54 columns with its indent; `not tested: data lines, clock, interrupt, loopback`, 52.
- The connector's label `J4` is from the schematic: whether the board prints it is unverified fact 7.
- A fault on either chip counts 1 in the summary. Not terminated with every line driven is ✓.

## 7. Proved Before Used

| Test | Uses | Proved by |
|---|---|---|
| SCC reset | one write | nothing; a dead chip is the walk's to find |
| SCC walk | SCC reads and writes | nothing (first access, probes) |
| SCC clock | VIA1's timer 2 | step 4 |
| SCC interrupt | level 4, autovector 28, the CPU mask | step 4 (levels 1, 2, the handler) |
| SCC loopback | the timer, transmitter, receiver | the clock, just before |
| SCSI walk | SCSI reads and writes | nothing (probes) |
| SCSI bus | the chip's bus drivers and receivers | the walk |

Rule 4: the serial ports' drivers stay off (RTS never set), DTR never set, WR11 bit 2 never set; no SCSI device selected, no command; RST once.

## 8. Build

`CSRCS` gains `src/scc.c` and `src/scsi.c`. Nothing else.

## 9. Tests

**New faults** (`tests/bench.lua`): SCC at `$50F0 4000` (8K), SCSI at `$50F1 0000` (first `$80` bytes).

| Function | Tap | Change |
|---|---|---|
| `scc_stuck(bit, x)` | read, the SCC | data bit forced |
| `scc_silent(x)` | read, the SCC | every byte reads x |
| `scc_alias_ab()` | read, channel A's control port; write, both control ports | a write tap keeps the last pointer value written; a read of A's control port writes it to B's control port and reads B's (guarded): MAME clears the pointer before a read tap sees the read |
| `scc_write(port, from, to)` | write, a port (0 B control …) | a write of `from` becomes `to` |
| `scc_xor(port, x)` | read, a port | xor x |
| `scsi_stuck(bit, x)` | read, every register | data bit forced |
| `scsi_silent(x)` | read, every register | x |
| `scsi_alias(line)` | read | a register with A`line` set reads the one with it clear |
| `scsi_force(reg, bit, x)` | read, one register | a bit forced (a bus line: CSD 0, CSBS 4, BSR 5) |
| `scsi_short(reg, a, reg2, b)` | read, CSD/CSBS/BSR | the two bits both read as their OR |

**Cases** (rows not listed as `clean`; every case: title `SE/30 DIAG 0.4`; the SCC line on row 9, the SCSI line on row 10 in `clean`):

| Case | Faults | Shows |
|---|---|---|
| `clean` | none | 9 `SCC UG12          registers, interrupt, clock 3.68 MHz     ✓`, 10 `SCSI UI12         registers, bus lines                     ✓` |
| `scc-stuck` | `scc_stuck(3, 0)` | SCC × (clock not measured); `data bit 3 reads 0 whatever is written`; `not tested: clock, interrupt, loopback` |
| `scc-ab` | `scc_alias_ab()` | SCC ×; `register line A/B has no effect`; `not tested: data lines, clock, interrupt, loopback` |
| `scc-silent` | `scc_silent(0)` | `SCC UG12          no answer ×` |
| `scc-clock` | `scc_write(0, 0x1C, 0x18)` (the TC's high byte on B's control port: 6318 instead of 7342, ticks 16% faster) | SCC × with `clock 4.28 MHz`; `clock 4.28 MHz, expected 3.67 MHz` |
| `scc-irq` | `scc_write(2, 0x0A, 0x02)` (WR9 without MIE, on A's control port) | SCC × with `clock 3.68 MHz`; `interrupt never arrives` |
| `scc-loop` | `scc_xor(4, 0x01)` | SCC ×; `loopback: sent $55, came back $54` |
| `scsi-stuck` | `scsi_stuck(5, 1)` | SCSI ×; `data bit 5 reads 1 whatever is written`; `not tested: bus lines` |
| `scsi-a0` | `scsi_alias(0)` | SCSI ×; `register line A0 has no effect`; `not tested: data lines, bus lines` (A1 would make the probe register read the bus: `no answer`) |
| `scsi-silent` | `scsi_silent(0)` | `SCSI UI12         no answer ×` |
| `scsi-db3-off` | `scsi_force(0, 3, 0)` | SCSI ×; `bus line DB3 (J4 pin 10): stays off when driven` |
| `scsi-short` | `scsi_short(0, 3, 0, 4)` | SCSI ×; `bus lines DB3 and DB4 move together (J4 pins 10, 23)` |
| `scsi-unterminated` | `scsi_force(4, 6, 1)` (BSY on) | `SCSI UI12         registers, bus lines driven ✓`; `bus line on, nothing driving it: BSY`; the two advice lines |
| earlier cases | as before | title 0.4; the SCC and SCSI lines of `clean` after the last row (the video RAM cases and `exception` as before). Where VIA1's timer 2 cannot be used (`via1-stuck-0`, `via1-invert`, `via1-rs0`, `many`): `SCC UG12          registers, interrupt, loopback           ✓` and `  not tested: clock, needs VIA1` |

**Not injected, and why**:

- A SCSI device being selected: the test never selects; MAME's CD-ROM would answer, and no case may try.
- The serial port's driver staying off: MAME has no driver chip.
- The SCC's D/C and A/B lines: a tap cannot move a write to another port, and the two channels share one register pointer; both checks run in every case on the good path. (`scc-ab` was dropped in phase 2: a read-only alias reads as `no answer`.)
- SCC recovery time: MAME does not model it.
- A real floating bus: MAME's bus reads released.

**For the real SE/30**, rows M4 adds to SPEC.md:

| What | Look at | What each outcome means |
|---|---|---|
| The SCC's and SCSI's addresses (unverified fact 1) | Both lines. | `no answer` on the healthy board: the address or spacing is wrong. |
| The serial clock | The SCC line. | `3.67 MHz`: as the Guide. Else: the clock on this board differs; check the bound. |
| The SCC's recovery time (unverified fact 6) | The SCC line on the healthy board. | ✓: the wait is long enough. Faults that vary from run to run: lengthen it. |
| `J4` on the board (unverified fact 7) | The board, by the DB-25. | Printed: as the screen says. Not: name the connector as it is printed. |
| The serial port stays quiet (unverified fact 3) | A modem or a meter on the modem port's TxD during the test. | Nothing: as designed. Activity: RTS does not gate the driver on this board; the loopback must change. |
| A drive notices only the reset (unverified fact 4) | A board with its drive: the SCSI line, then boot with the stock ROM. | ✓ and a normal boot: as designed. |
| No terminator (unverified fact 5) | A board with nothing on SCSI. | `bus lines driven ✓` with the advice: as designed. A board that reads all lines off with nothing plugged in has its own terminators. |
| Register 6 as the A2 reference (unverified fact 2) | No `register line A2` on the healthy board. | One: register 6 reads 0x84 by chance on this board; pick another reference. |
