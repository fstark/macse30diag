# M3 Main RAM — Detailed Design

Implements the specification in [RAM.md](RAM.md), within the ladder and rules of [SPEC.md](../SPEC.md) and the conventions of [STYLE.md](../STYLE.md).

---

## 1. Files

```
src/
  ram.c      new   step 5: the overlay, the banks, their data and address lines, the Main RAM line
  crt.S            + probe_read32, probe_write32
  diag.h           + the ram.c interface, the probes
  main.c           + ram_test after the VIAs
  text.c           + the rule for a report longer than the frame
  report.S         title 0.3
tests/bench.lua    + the RAM faults; every tap put back after a change of the memory map
tools/bench.py     + a case's RAM size (ram: line), MAME's -ramsize, 8M by default
tests/cases/       + the M3 cases; every earlier case gets title 0.3 and its Main RAM line
```

- **One file for the step**, as `vram.S` for step 3. It drives VIA1 and VIA2 through their table entries of M2 (`via1_chip`, `via2_chip`, `chip_reg`).
- **Reuse**: the M1 video RAM algorithms (walking bits with the opposite value next door, Barr's address lines compared on the good data bits), now in C on 32-bit longs. The M2 probes, extended to longs.

## 2. Hardware Used

MAME citations are tag `mame0289`: `macii.cpp` is `src/mame/apple/macii.cpp`, `6522via.cpp` is `src/devices/machine/6522via.cpp`. "Guide" is *Guide to the Macintosh Family Hardware*, 2nd edition (1990), by printed page. "Schematic" is the redraw of Apple drawing 050-0253-01 (RetroTech wiki).

| What | Value | Source |
|---|---|---|
| Overlay | VIA1 PA4: 1 overlay on, 0 off. Port A drives `(ORA & DDRA) \| ~DDRA`: DDRA bit 4 = 1 with ORA bit 4 = 0 turns it off | Guide p.131, Table 4-5 p.163; `macii.cpp:437-443`, `6522via.cpp:584-587`, `866-913` |
| Overlay on, MAME | only the 256K ROM at 0; nothing else below `$4000 0000` | `macii.cpp:297` |
| Overlay on, real | all of `$0000 0000`-`$3FFF FFFF` is ROM | Guide p.131 |
| Overlay off, MAME | the ROM leaves 0 (`unmap_readwrite`), RAM is installed with `via2_out_a(0x3f)`, PA6-7 taken as code 0 whatever VIA2 drives | `macii.cpp:301`, `586` |
| RAM size bits | VIA2 PA7 = v2RAM1, PA6 = v2RAM0, outputs: the size of bank A's chips, 00 256K, 01 1M, 10 4M, 11 16Mbit; they set where the glue stops selecting bank A | Guide Table 4-9 p.166, Table 4-10 p.167 |
| Bank B, real | starts where bank A ends: 4 SIMMs × chip size, so 1, 4, 16 or 64 MB (inferred from Table 4-10 and Table 5-2) | Guide p.167, p.193 |
| Bank B, MAME | RAM is one flat buffer: bank B always follows bank A. The PA6-7 code only decides whether all of it is mapped: if 1, 2, 8 or 32 MB (codes 0-3) is above the RAM size, only 1 MB is. Above the RAM: a mirror of bank A for 2M and 8M (and larger), of bank B for 5M, nothing for 1M, 4M and 16M | `macii.cpp:574-705` (591-605, 612-630, 673-702) |
| MAME's sizes | `-ramsize` 1M, 2M (default), 4M, 5M, 8M, 16M, 17M, 20M, 32M, 64M, 65M, 68M, 80M, 128M; split A+B as 1+0, 1+1, 2+2, 4+1, 4+4, 16+0, 16+1, 16+4, 32+0, 64+0, 64+1, 64+4, 64+16, 64+64 MB | `macii.cpp:1028`, `1064`, `610-670` |
| No SIMMs in MAME | RAM is one flat buffer; no byte lane or socket | `ram.cpp:174` |
| Unmapped, MAME | reads 0, writes dropped, no bus error | `emumem_aspace.cpp:731`, `emumem_heun.cpp:8-18`, `62-72` |
| Unmapped, real | not settled: the Guide says RAM and ROM repeat through unused space (p.193), and that an access with no device bus-errors (p.135, for cards) | Guide |
| Banks and sockets | bank A: SIM3A D0-7, SIM3B D8-15, SIM4A D16-23, SIM4B D24-31. Bank B: SIM1A D0-7, SIM1B D8-15, SIM2A D16-23, SIM2B D24-31 | Schematic sheet 3; Guide p.216 |
| Board labels | `SIMM1` to `SIMM4`, one per pair of sockets; SIMM1 nearest the board's lower edge, SIMM4 at the top | Fred's board 820-0260-10, photo of 2026-11-21 |
| SIMMs | 30-pin, 8 bits (a ninth chip is not wired); a bank holds four SIMMs of one size or none; bank A is never empty; the larger SIMMs go in bank A | Guide p.211; Apple technote HW 25 |
| DRAM addresses | RA k is A(2k+3) or A(2k+2): a 256Kbit chip uses A2-A19, 1M A2-A21, 4M A2-A23, 16M A2-A25 (RA0-3 read, RA4-11 inferred from the pattern) | Schematic sheets 2, 10 |
| Taps and map changes | a change of the memory map drops the taps in it; `space:add_change_notifier` and `tap:reinstall()` put them back | `emumem_hedr.ipp:268-282`, `luaengine_mem.cpp:230-306`, `652-672` |
| `-ramsize` | the RAM size option | `emuopts.cpp:209` |

**Unverified facts**, each with the check that settles it:

1. **Where bank B starts on the real board**: Guide p.167 (inferred) says 4 × the SIMM size; MAME differs. The ROM finds it by probing (5.3), so it works either way. *Check*: M7, the sizes on the Main RAM line against the SIMMs installed.
2. **Which socket of each pair is A** (D0-7 or D16-23). *Check*: M7, one SIMM pulled.
3. **What an empty bank B, or space past the RAM, gives on the real board**: a floating value, a mirror, or a bus error. All three are handled (5.3). *Check*: M7 on a board with bank B empty.
4. **The 16 Mbit codes and 128 MB on the real SE/30** (HW 25 calls 4 and 16 MB SIMMs untested). *Check*: M7, Fred's 128 MB board.
5. **The RA4-RA11 address pattern** (inferred). *Check*: the schematic's sheet 10, by reading; it only matters for which lines a bank uses, which the ROM gets from the size anyway.

## 3. Memory Layout

Unchanged from M2: the image, and the workspace in page 1 of video RAM. Main RAM holds nothing of the ROM's: the tests write their patterns and leave them.

The addresses the tests use, for a bank at `base` of size `S` (a power of 2):

| What | Addresses |
|---|---|
| Data lines | `base`, and `base + 4` for the opposite value |
| Sizing | `base + 2^k` for k = 20 up to log2(S) − 1, and `base` |
| Address lines | `base + 2^k` for k = 2 up to log2(S) − 1, and `base` |

## 4. Conventions and Interfaces

STYLE.md holds. Added to `diag.h`:

```c
/* crt.S */
int probe_read32(const volatile uint32_t *p, uint32_t *v);   /* 0, or -1 on a bus error */
int probe_write32(volatile uint32_t *p, uint32_t v);          /* 0, or -1 */

/* ram.c */
struct bank {
    uint8_t  present;        /* some data bit follows writes */
    uint8_t  code;           /* chip size 0-3: 256K, 1M, 4M, 16Mbit; the SIMM is 256K << 2*code */
    uint32_t base, size;     /* size = 4 SIMMs */
    uint32_t zero, one;      /* data bits read 0 / 1 whatever is written */
    uint8_t  has_pair;       /* two data bits move together */
    uint8_t  pair_lo, pair_hi;  /* their CPU data bits, lo < hi */
    uint32_t lines_bad;      /* bit k: address line k has no effect */
};
struct ram_result {
    uint8_t needs;           /* bit 0: VIA1, bit 1: VIA2; then not tested */
    struct bank a, b;
};
void ram_test(const struct result *via1, const struct result *via2, struct ram_result *r);
int  ram_report(const struct ram_result *r);   /* draws; 1 if a fault */
```

- CPU data bit `n` is in socket lane `n / 8` of its bank, as SIMM data bit `n % 8` (the long's D31-D24 is lane 3).
- Socket names: `"SIMM3A", "SIMM3B", "SIMM4A", "SIMM4B"` for bank A lanes 0-3, `"SIMM1A" … "SIMM2B"` for bank B.

## 5. Routines

### 5.1 Overlay off (`ram.c`)

```
if a VIA has NO_ANSWER, LINES_FAIL or DATA_FAIL: needs |= that VIA; return
VIA1: R(15) = 0x00 ; R(3) |= 0x10      | ORA without handshake (nothing before has written it), then DDRA: PA4 driven, low
VIA2: R(3) = 0xC0                       | DDRA: only PA6-7 driven
      set_code(0): R(15) = 0x00         | from here, PA6-7 = code: set_code(c) writes R(15) = c << 6
```

- Register 15 is ORA without the handshake, so PCR's CA2 modes play no part (`6522via.cpp:888-895`). No step before writes ORA, so 0 changes no other pin's latch. M5 and M6 may need a read-modify-write of bit 4 only (PA5 is the floppy head select, `macii.cpp:441`).
- Only PA4 of VIA1 and PA6-7 of VIA2 become outputs. PA6 of VIA1 (the screen page) stays an input, as after reset: page 2 stays shown.
- In MAME the ROM leaves 0 and RAM comes in at once (`macii.cpp:301`). VIA2 is written after the overlay goes off, because MAME takes PA6-7 as code 0 at that moment.

### 5.2 Data lines of a bank (`bank_data`)

As M1's video RAM data lines (HELLO_DESIGN.md §5.3) on the long at `base`, the opposite value at `base + 4`, with the probes (a bus error counts as no bit following). Then the pair, exactly one follower, as M1.

```
present = (zero | one) != 0xFFFFFFFF
G = ~(zero | one)                        | the good bits
```

### 5.3 Sizing

Bank A's chip size, with `check(base, c)`: RAM answers on the good bits at `base + 2^k` for k = 20 … 2c+19, each different from `base` (Barr, as M1: p at every `base + 2^k`, q at `base`, each must still read p). Lines 2 to 19 are left to 5.4: every size has them.

```
bank_data(A at 0, code 0)                | 0 to 1M is bank A under any code
if not present: A absent; B not tested; return
for c = 3 down to 0: set_code(c); if check(0, c): break       | c = 0 always passes
A.code = c, A.size = 1M << 2c ; set_code(c)
```

- **Why from the top**: in MAME a code too large maps only 1 MB, and the check fails on absent RAM; on the real board it makes bank A alias, and the check fails on q. Both fall to the right code.
- **Every MAME size**, by `macii.cpp:574-705` (traced by the review):

  | Size | Code | Larger codes fail because | Bank B |
  |---|---|---|---|
  | 1M | 0 | only 1M is mapped | unmapped: empty |
  | 2M | 0 | code 1: 2M-3M mirrors 0 | 1M, code 0 |
  | 4M | 1 | codes 2, 3: only 1M mapped | unmapped: empty |
  | 5M | 1 | codes 2, 3: only 1M mapped | 1M: 5M mirrors 4M, so code 0 |
  | 8M | 1 | code 2: 8M mirrors 0 | 4M, code 1 |
  | 16M | 2 | code 3: only 1M mapped | unmapped: empty |
  | 128M | 3 | | 64M, code 3 |

  The mirror check (bank B a mirror of bank A) never fires in MAME: it is for the real glue.
- **Limit**: an open address line above A19 makes the bank look like smaller SIMMs (A21 open on 1M SIMMs reads as 256K SIMMs). The sizes on the line are the evidence: they do not match the SIMMs installed. Accepted.
- **Limit**: A2 with no effect makes `base + 4` the same long as `base`: every bit fails both ways and bank A reads as `no SIMM answers` (as M1's video RAM, HELLO_DESIGN.md §7). Accepted: the verdict is right.

Bank B at `base = A.size`:

```
mirror: write P at 0, ~P at base, read 0: if it changed on G_A, B is a mirror of A: empty
bank_data(B at base) with the probes; not present: B empty
d = largest d ≤ A.code with check(base, d)       | the larger SIMMs are in bank A (Guide p.211)
B.code = d, B.size = 1M << 2d
```

Every access of step 5 uses the probes: past the RAM, or where the real glue puts bank B, a real board may bus-error (unverified fact 3).

**The instruction cache is on for the whole step** (CACR `0x0009`, then `0x0008` at its end, as `busy_loop`). With it off, the 68030 fetches opcodes from the ROM between the write at `base + 4` and the read at `base`: on a floating bus, the read would return opcode bits instead of the opposite value, and an empty bank could seem to answer.

### 5.4 Address lines of a bank (`bank_lines`)

M1's address line test (HELLO_DESIGN.md §5.4) on longs, compared on the bank's good bits G, through the probes (a bus error counts as a changed read):

```
for k in 2 .. log2(size)-1: write p at base+2^k
write q at base
for k: if (read(base+2^k) ^ p) & G: lines_bad |= 1<<k       | stuck low or open
write p at base
for j: write q at base+2^j ; if (read(base) ^ p) & G: lines_bad |= 1<<j ; write p at base+2^j
```

`p = 0xAAAAAAAA`, `q = 0x55555555`. No pair search: a short between two lines shows as one or both with no effect.

### 5.5 `ram_test` and `main`

`main` after the VIAs: `ram_test(&r1, &r2, &rr); faults += ram_report(&rr);`. The whole step is a few thousand accesses: well under a second, whatever the size.

## 6. Report

**The Main RAM line** (row after the VIAs):

| Line | When |
|---|---|
| `Main RAM          SIMM3+4: 4 x 1MB   SIMM1+2: 4 x 1MB     OK` | both banks sized, no fault |
| `Main RAM          SIMM3+4: 4 x 1MB   SIMM1+2: empty       OK` | bank B empty |
| `Main RAM          SIMM3+4: 4 x 1MB   SIMM1+2: 4 x 1MB   FAIL` | a fault |
| `Main RAM          SIMM3+4: none                         FAIL` | bank A absent |
| `Main RAM          needs VIA1                         SKIPPED` | VIA1 failed (`needs VIA2`, `needs VIA1 and VIA2`) |

On the screen, a bank is named by the board's labels of its sockets: `SIMM3+4` (bank A), `SIMM1+2` (bank B); a SIMM's size as it is sold: `256K`, `1MB`, `4MB`, `16MB`. The longest found text, `SIMM3+4: 4 x 256K   SIMM1+2: 4 x 256K`, ends at column 54, before `FAIL` at 56.

**Evidence lines**, two spaces of indent, bank A's then bank B's, each bank in this order:

| Line | When |
|---|---|
| `  SIMM3+4: no SIMM answers` | bank A absent |
| `  not tested: SIMM1+2` | bank A absent |
| `  SIMM3A data bit 2 and SIMM3B data bit 6 move together` | the pair |
| `  SIMM3A: missing or dead` | all 8 of its bits fail |
| `  SIMM3A: data bit 5 reads 0 whatever is written` | one bit, reads 0 (`reads 1`: one bit reads 1) |
| `  SIMM3A: data bit 7 does not follow writes` | one bit, both ways, not of the pair |
| `  SIMM3A: data bits 1, 5 read 0` | several bits, all read 0 (`read 1`, `do not follow writes`) |
| `  SIMM3A: data bits 1, 5, 7 fail` | several bits of different kinds |
| `  SIMM3+4: address line 9 has no effect` | each line: all of them up to 5, else the first 4 |
| `  SIMM3+4: and 2 more address lines fail` | more than 5 lines |

- One line per SIMM: the pair's bits are left out of it, as in M1.
- The longest: `  SIMM3A: data bits 0, 1, 2, 3, 4, 5, 6 do not follow writes`, 60 columns.
- **Row bound**: per bank 1 pair + 4 SIMMs + 5 address lines = 10, so 21 for Main RAM with its line. With the VIAs' worst case when RAM still runs (each VIA at most 4 rows), rows 6 to 34. Rows 6 to 38 give 33.
- **The rule for a longer report** (`text.c`): a line that would go past row 38, the last row of tests, is not drawn, and row 38 is cleared and becomes `  and more not shown`. M3 cannot reach it (the bound above); it guards the later milestones.

**Summary**: Main RAM with FAIL counts 1. SKIPPED counts nothing: the VIA that caused it is already counted.

## 7. Proved Before Used

| Test | Uses | Proved by |
|---|---|---|
| Overlay off | VIA1 ORA, DDRA; PA4 | step 4, VIA1's register and data lines |
| Bank size code | VIA2 ORA, DDRA; PA6-7 | step 4, VIA2's |
| Bank A data lines | RAM at 0 and 4 | nothing before; 0 to 1M is bank A whatever the code |
| Sizing | RAM at 2^k, the good bits | bank A's data lines |
| Address lines | RAM at base + 2^k, the good bits | the data lines and the size |
| Bank B | as bank A, at its base | bank A's size |

Writes go to main RAM and to VIA1 port A (PA4 only) and VIA2 port A (PA6-7 only). The clock chip (VIA1 port B) is not touched (rule 4).

## 8. Build

- `CSRCS` gains `src/ram.c`. Nothing else changes.
- `tools/bench.py`: a case may have a line `ram: 16M`; MAME gets `-ramsize` with it, `8M` when absent.

## 9. Tests

**New faults** (`tests/bench.lua`). `lo` and `hi` bound the RAM addresses the fault touches (a bank, for a case's RAM size). Bits are the CPU's, D0-D31 of the long.

| Function | Tap | Change |
|---|---|---|
| `ram_stuck(lo, hi, bit, x)` | read, lo-hi | data bit forced to x |
| `ram_follow(lo, hi, m, n)` | read, lo-hi | data bit m := data bit n |
| `ram_dead(lo, hi, lane, x)` | read, lo-hi | the byte of `lane` (0: D0-7 … 3: D24-31) reads x |
| `ram_alias(lo, hi, line)` | read, lo-hi | an address with bit `line` set reads the long with it clear (a guarded `read_u32`) |

- **The RAM taps act only once the overlay is off.** The script's taps are in place before the CPU first reads SSP and PC through the overlay at 0 (`mame.cpp:344-347`, `m68kcpu.cpp:868-871`): a RAM tap there would change the reset vectors. `bench.lua` sets a flag on the first change notification `"rw"` (the `unmap_readwrite` of `macii.cpp:586`); until then the RAM taps pass the data unchanged.
- **The taps below `$4000 0000` are put back** when the map changes (the overlay going off, each code): `space:add_change_notifier` calls `reinstall()` on them. The ROM, VIA and video RAM taps are outside the remapped range and are left alone.
- Bytes are changed on the lanes `mem_mask` selects, as video RAM's taps.

**Bank ranges** in the cases: 8 MB: A `0x000000`-`0x3FFFFF`, B `0x400000`-`0x7FFFFF`.

**The cases.** Rows not listed are as `clean`; every case has the title `SE/30 DIAG 0.3`. `RAM_OK(x)` is `Main RAM          x` + spaces + `OK`, `RAM_FAIL(x)` the same with `FAIL`.

| Case | RAM | Faults | Rows that differ from clean |
|---|---|---|---|
| `clean` | 8M | none | 8 `RAM_OK(SIMM3+4: 4 x 1MB   SIMM1+2: 4 x 1MB)` |
| `ram-1m` | 1M | none | 8 `RAM_OK(SIMM3+4: 4 x 256K   SIMM1+2: empty)` |
| `ram-2m` | 2M | none | 8 `RAM_OK(SIMM3+4: 4 x 256K   SIMM1+2: 4 x 256K)` |
| `ram-4m` | 4M | none | 8 `RAM_OK(SIMM3+4: 4 x 1MB   SIMM1+2: empty)` |
| `ram-5m` | 5M | none | 8 `RAM_OK(SIMM3+4: 4 x 1MB   SIMM1+2: 4 x 256K)` |
| `ram-16m` | 16M | none | 8 `RAM_OK(SIMM3+4: 4 x 4MB   SIMM1+2: empty)` |
| `ram-128m` | 128M | none | 8 `RAM_OK(SIMM3+4: 4 x 16MB   SIMM1+2: 4 x 16MB)` |
| `simm3a-bit5` | 8M | `ram_stuck(0, 0x3FFFFF, 5, 0)` | 8 FAIL; 9 `  SIMM3A: data bit 5 reads 0 whatever is written`; 40 `1 fault.` |
| `simm3a-mixed` | 8M | `ram_stuck(…A, 1, 0)`, `ram_stuck(…A, 5, 0)`, `ram_stuck(…A, 7, 1)` | 9 `  SIMM3A: data bits 1, 5, 7 fail` |
| `simm2b-dead` | 8M | `ram_dead(0x400000, 0x7FFFFF, 3, 0xFF)` | 9 `  SIMM2B: missing or dead` |
| `simm-short` | 8M | `ram_follow(0, 0x3FFFFF, 14, 2)` | 9 `  SIMM3A data bit 2 and SIMM3B data bit 6 move together` |
| `bank-a-dead` | 8M | `ram_dead(…A, n, 0)` for n = 0 to 3 | 8 `Main RAM          SIMM3+4: none` … `FAIL`; 9 `  SIMM3+4: no SIMM answers`; 10 `  not tested: SIMM1+2` |
| `bank-a-line9` | 8M | `ram_alias(0, 0x3FFFFF, 9)` | 9 `  SIMM3+4: address line 9 has no effect` |
| `bank-b-line12` | 8M | `ram_alias(0x400000, 0x7FFFFF, 12)` | 9 `  SIMM1+2: address line 12 has no effect` |
| `bank-a-many-lines` | 8M | `ram_alias(…A, k)` for k = 3 to 8 | 9 to 12 lines 3 to 6; 13 `  SIMM3+4: and 2 more address lines fail` |

`needs VIA2` is shown by M2's `via2-stuck-1`, which gains the Main RAM line.
| earlier cases | 8M | as before | title 0.3; when both VIAs' lines passed, the Main RAM line of `clean`; when one failed, `needs VIAn` SKIPPED after the VIA lines; the video RAM cases and `exception` as before |

- In `bank-a-dead`, the probes read the tap's 0 on every lane: no bit follows, bank A is absent.
- In `simm2b-dead`, bank B is present (three lanes answer), so it is sized on its good bits.

**Not injected, and why**:

- A high address line (above A19) with no effect: it shows as smaller SIMMs (5.3), which the case `ram-5m` covers in effect.
- A bus error past the RAM: MAME raises none (section 2). The probes' path is M2's.
- Bank B a mirror of bank A: MAME's map never makes one where bank B is looked for.
- A floating bus where bank B would be: MAME reads 0.
- Bank B at the real glue's address: MAME's map differs (unverified fact 1).
- `and more not shown`: M3 cannot reach it (section 6).

**For the real SE/30**, rows M3 adds to SPEC.md:

| What | Look at | What each outcome means |
|---|---|---|
| Where bank B starts (unverified fact 1) | The Main RAM line on a board with both banks full. | Both sizes right: the probing works on the real glue. B wrong or empty: the glue puts bank B elsewhere; read its address from the Guide again. |
| Which socket of a pair is A (unverified fact 2) | Pull one SIMM of a pair, run. | `SIMMnA: missing or dead` or `SIMMnB`: the socket pulled is that one. Write it down in the glossary. |
| An empty bank B (unverified fact 3) | A board with only SIMM3 and SIMM4 filled. | `SIMM1+2: empty`: as designed (a bus error, a mirror and a floating bus all read as empty). B with sizes, or a failing bank B: a floating bus was read as RAM; look at its evidence lines. |
| 128 MB (unverified fact 4) | Fred's 128 MB board. | `SIMM3+4: 4 x 16MB   SIMM1+2: 4 x 16MB`. |
| Several boards | Fred's SE/30s with different RAM. | Each Main RAM line matches its SIMMs. |
