# The investigation ROM

The run of 2026-11-29 on Fred's healthy SE/30 (128 MB, `TODO.md` and the photo of that day) showed four tests failing on a board that works with Apple's ROM: ADB, sound, SWIM, and the quick RAM test on SIMM2B. MAME cannot show why: each of these behaves differently there. The investigation ROM shows raw values instead, one run and one photo per round, before anything is fixed.

It is not the diagnostic ROM: values for us to read, no verdicts. Nothing reaches a disk.

```
make probe          # on Fred's Linux machine: make CROSS=m68k-linux-gnu- probe
```

**Retired in M7** (2026-11-29): `make probe` and `src/probe.c` are gone; probe 2's code is in commit `d9364ef`; probe 1's was replaced by probe 2 before any commit.

The four chip files are `build/probe-simm/uc1.bin` to `uc4.bin`, laid out as the known-good set (`uc4` holds D24-D31).

## Round 1, 2026-11-29: what it showed

Probe 1 ran the ROM's first steps, the VIA walk and the RAM sizing, then read the SWIM, the sound chip, RAM and ADB raw. [MAME's picture](probe1-mame.png); the board's is Fred's photo of that day.

- **SWIM:** D reads `FF`, E `80`, C `FF`, the same on all four byte lanes (MAME: D `80`). The access that selects the status does not return it; the next one does. The diagnostic ROM's first SWIM check read the status on the selecting access and took the `FF` for "no answer". **Fixed:** it selects, then reads at E (`src/swim.c`, `status()`), which MAME's cases also pass.
- **Sound:** the chip plays in every way tried, the ROM's included: five beeps heard. Its status register (`$804`) reads `00` all the time (MAME: `01` when half empty), so the ROM's sample-rate measure never sees a sample go and says `plays no sample`. Out of reset the registers read `00 01 80 00 00 00 03 00 …` from `$800` (MAME: all `00`). Round 2 watches its interrupt line instead.
- **RAM:** every long read in SIMM1+2, at every address tried, has `FF` in D24-D31 (SIMM2B's byte), whatever the order or the delay: `FF345678` for `12345678`. One byte read at SIMM1+2's first address read back right. The long RAM test compares only the bits the quick test found good, so it never tested SIMM2B: its silence was not a clean bill. Open, on the board: does Apple's ROM see 128 MB (About This Mac), and does the fault follow SIMM2B when it is swapped with SIMM1A?
- **ADB:** all exchanges as in MAME, the interrupt line off, keyboard and mouse found every time. The diagnostic ROM's failure comes from what runs before its ADB test, which probe 1 did not run.
- **VIA:** the timer counts are 8058 over the ROM's loop against MAME's 8025: the `787 kHz` of the report is the 68030's speed over that loop, not the VIAs' clock.

## Round 2: ADB inside the real pass, and the sound chip's interrupt

Probe 2 runs the diagnostic ROM's own pass, every test and the long RAM test between passes included, drawing only what is below. [MAME's picture](probe2-mame.png) is the reference. The title reads `SE/30 DIAG PROBE 2`.

### The run

1. Keyboard and mouse plugged in, no floppy, power on.
2. Two short beeps per pass are the sound probe.
3. **Photograph the whole screen at pass 3 or later**: the first pass has no long RAM test before it. Sharp enough to read every digit.

### The rows

**ADB, twice** (rows 6-12 and 13-19): once at the start of the pass, right after the last pass's long RAM test; once where the diagnostic ROM tests ADB, after the clock chip. The first row of each:

```
ADB pass start: PB3 off, set up off, ACR 00 DDRB 00
```

the controller's interrupt line as found (`PB3 on` is the run's `interrupt to VIA1 PB3 stays on`), after the ROM sets the VIA up, and the VIA's ACR and DDRB as found. Then six exchanges: the keyboard and the mouse asked who they are (`2F`, `3F`), for their data (`2C`, `3C`), and who they are again. Each row:

```
2F 215   22+3478 01+214 00-238 ok
```

- `2F`: the command; `215`: counts until the controller took it (`none`: never); `H` after it: the interrupt line was on then, a reply held from the controller's own polling.
- Each byte that came back: its value, `+` interrupt line off or `-` on, and its counts.
- The end: `ok`, `no device` (the line on at the first byte), `short`, `endless`, `dead`.

In MAME both traces read `ok` for `2F` and `3F`, `no device` for `2C` and `3C`; an `H` on the first `2F` of the second trace is MAME's controller holding a reply too.

Then the diagnostic ROM's own ADB line, as it would draw it, and its first two evidence lines (row 20 on): the run's failure, if it comes, shows here, under the traces that preceded it.

**VIA, RAM** (rows 23-25 in MAME): the VIA counts and the quick test's banks, as in round 1, to see they hold.

**SWIM:** the diagnostic ROM's SWIM line with the fix. Expected: `registers, …`, its drives, and ✓.

**Sound** (last three rows): VIA2's PCR and IER, then the FIFO filled as the diagnostic ROM does, mono then stereo, 300 ms watched on VIA2's CB1 flag (the sound chip's interrupt, `UE10 pin 13 to UK11 pin 19`):

```
CB1 mono   pre 0 n 9 @7857 +18021 22256Hz st 01
```

- `pre`: CB1's flag before playing (0); `n`: flags seen, a refill of 512 samples on each (MAME: 9).
- `@`: counts to the first flag; `+`: from the first to the second, 512 samples, and the sample rate that makes (MAME: about 18 020 and 22 256 Hz; Apple's figure 22 254.5 Hz, Guide p.400).
- `st`: the status bits read at the flags (MAME `01`; round 1 says `00` on the board).

`n 9` with a rate near 22 255 Hz: the interrupt works, and the ROM measures the rate on it instead of the status. `n 0`: the interrupt never reaches VIA2 either, and the rate cannot be measured by polling; `n 1`: one flag, then the line stays on (cleared only by something the ROM does not do).

### What it showed, 2026-11-29 (pass 3)

Before this run Fred reseated the SIMMs, which were loose, and swapped SIMM2B with SIMM1A; with Apple's ROM the Mac sees 128 MB.

- **RAM:** both banks clean, `0:00000000 1:00000000`. SIMM2B's `FF` of round 1 was a loose SIMM: the quick test was right.
- **SWIM:** `registers, drive on J8, none on J6` ✓: the fix works on the board.
- **ADB:** at the pass start the line is off and every exchange is as in MAME. Before the test the line is on, and the first `2F` is `H` with `6D 01` at once (196 counts): the mouse's answer to `3F`, the last command of the first trace, which the controller kept sending on its own and held. A Talk register 3 always gets an answer, so after one the controller holds a reply and turns PB3 on: normal on the board, while the diagnostic ROM takes PB3 on at its start for a fault. The ROM's own test, run at once after the second trace, passed (`controller, keyboard, mouse` ✓).
- **Sound:** `n 0` in both ways, status `00`, VIA2's PCR `00` (CB1 on a falling edge, as MAME, which inverts the chip's line, `macii.cpp:283-286`) and IER `80`. The chip's interrupt does not reach VIA2 in 300 ms of playing. A weak lead: `$F09` and `$F29` are the later chips' interrupt enables (bit 0 at 1: off, `asc.cpp:42`, `52`, `63`), which MAME lists as EASC-only, yet reads as 1 on the original chip too, "known to return 1" (`asc.cpp:334-336`).
- **VIA:** 8034 and 8058 again.
