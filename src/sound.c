/* sound.c: the sound chip (Apple Sound Chip, UE10): its memory and data and
   address pins, a register, and a tone for the person at the board. Its
   interrupt and sample rate are not checked from M7: on the board neither
   its status nor its interrupt moved (docs/m7-real/REAL.md).
   See docs/m5-rest/REST_DESIGN.md, sections 2, 5.2 and 6. */
#include "diag.h"

/* A byte per address, mirrored to 0x50F14000 (macii.cpp:905). 0x000-0x7FF
   RAM, 0x800 on registers (asc.cpp:21-40). */
#define ASC_BASE    0x50F14000
#define R_MODE      0x801
#define R_CONTROL   0x802
#define R_FIFOMODE  0x803
#define R_STATUS    0x804       /* a read clears it and the interrupt (asc.cpp:321-332) */
#define R_VOLUME    0x806       /* bits 5-7 to the Sony chips */
#define R_RATE      0x807
#define FAR         0x7FF       /* the opposite value goes here */



/* UE10's pins, from the schematic (sheet 8 and the pin matrices): data bit n
   is the chip's Dn, the CPU's D24 + n. */
static const uint8_t data_pin[8] = { 22, 21, 20, 19, 18, 17, 16, 15 };
static const uint8_t addr_pin[12] = { 41, 42, 43, 44, 1, 2, 3, 4, 7, 8, 9, 10 };
static const char *const data_name[8] = { "D24", "D25", "D26", "D27", "D28", "D29", "D30", "D31" };
static const char *const addr_name[12] = { "A0", "A1", "A2", "A3", "A4", "A5",
                                          "A6", "A7", "A8", "A9", "A10", "A11" };

static int bus_error;

static uint8_t rd(unsigned off)
{
    int v = probe_read8((volatile uint8_t *)(ASC_BASE + off));

    if (v < 0) {
        bus_error = 1;
        return 0;
    }
    return (uint8_t)v;
}

static void wr(unsigned off, uint8_t v)
{
    if (probe_write8((volatile uint8_t *)(ASC_BASE + off), v) < 0)
        bus_error = 1;
}

/* v to cell 0, the opposite to the far cell, then cell 0 read back: an open
   pin reads the opposite, not v (SPEC.md, the register walk). */
static uint8_t try_cell(uint8_t v)
{
    wr(0, v);
    wr(FAR, (uint8_t)~v);
    return rd(0);
}

/* The data pins: a walking 1 and a walking 0, then the pair (as walk.c's). */
static void data_pins(struct sound_result *r)
{
    unsigned n, m;

    for (n = 0; n < 8; n++) {
        uint8_t bit = (uint8_t)(1 << n);

        if (!(try_cell(bit) & bit))
            r->zero |= bit;
        if (try_cell((uint8_t)~bit) & bit)
            r->one |= bit;
    }
    for (m = 0; m < 8 && !r->pair; m++) {
        unsigned found = 0, follows = 0;

        if (!((r->zero & r->one) >> m & 1))
            continue;
        for (n = 0; n < 8; n++) {
            if (n == m)
                continue;
            if (!(try_cell((uint8_t)(1 << n)) >> m & 1))
                continue;
            if (try_cell((uint8_t)~(1 << n)) >> m & 1)
                continue;
            found = n;
            follows++;
        }
        if (follows == 1)
            r->pair = (uint8_t)(0x80 | (found < m ? found | m << 3 : m | found << 3));
    }
}

/* The address pins A0-A10 by powers of two (never 0x709, 0x729: MAME reads
   them 0, asc.cpp:657-667), A11 by a register against the RAM below it. */
static void address_pins(struct sound_result *r)
{
    unsigned k;

    wr(0, 0x55);
    for (k = 0; k < 11; k++)
        wr(1u << k, 0x55);
    for (k = 0; k < 11; k++) {
        wr(1u << k, 0xAA);
        if (rd(0) != 0x55 || rd(1u << k) != 0xAA)
            r->lines_bad |= (uint16_t)(1 << k);
        wr(1u << k, 0x55);
    }
    wr(6, 0x5A);
    wr(R_VOLUME, 0xA0);
    if (rd(6) != 0x5A || (rd(R_VOLUME) & 0xE0) != 0xA0)
        r->lines_bad |= 1 << 11;
    wr(R_VOLUME, 0);
}

static uint32_t t2(void)
{
    return via_counter(&via1_chip, 8, 9);
}

/* The tone (M7, docs/m7-real/REAL_DESIGN.md 5.6): a square wave of about
   1 kHz (11 samples at $C0, 11 at $40) on both channels for about 345 ms, at
   volume 3 of 7. On the board neither the status nor the interrupt ever
   moved (docs/probe/PROBE.md), so the ROM keeps its own pace: VIA1's timer
   2 when it can be used (the chip and the VIAs run from one crystal), else
   rounds of busy_loop. */
#define FIRST       0x3FE       /* the first fill: heard on the board (probe 1) */
#define QUEUE       0x300       /* samples kept queued once the first ran down */
#define TONE_COUNTS 270270u     /* 345 ms of VIA1 timer 2 (783.36 kHz) */
#define TAIL_COUNTS 27000u      /* QUEUE samples' time: the last ones play */
#define ROUNDS      200000u     /* at most, either way */
#define BLOCK_TURNS 90000u      /* busy_loop: about 46 ms, FIRST samples' time */
#define BLOCKS      7

static unsigned phase;

static void sample(void)
{
    uint8_t v = phase < 11 ? 0xC0 : 0x40;

    if (++phase == 22)
        phase = 0;
    wr(0, v);
    wr(0x400, v);
}

static void tone(int timed)
{
    uint32_t written, gone = 0, prev, now, i;

    wr(R_MODE, 0);
    wr(R_VOLUME, 0x60);
    wr(R_RATE, 0);
    wr(R_CONTROL, 0x02);                  /* stereo: FIFO B at 0x400 */
    wr(R_FIFOMODE, 0x80);                 /* the FIFO cleared */
    wr(R_FIFOMODE, 0x00);
    (void)rd(R_STATUS);
    wr(R_MODE, 1);
    phase = 0;
    for (written = 0; written < FIRST; written++)
        sample();
    if (timed) {
        *chip_reg(&via1_chip, 8) = 0xFF;
        *chip_reg(&via1_chip, 9) = 0xFF;
        prev = t2();
        for (i = 0; i < ROUNDS && gone < TONE_COUNTS + TAIL_COUNTS; i++) {
            (void)rd(0x800);              /* brings MAME's chip up to date (asc.cpp:309) */
            now = t2();
            gone += (prev - now) & 0xFFFF;
            prev = now;
            while (gone < TONE_COUNTS && written < gone * 10 / 352 + QUEUE) {
                sample();                 /* 35.2 counts a sample */
                written++;
            }
        }
    } else {
        for (i = 0; i < BLOCKS; i++) {
            busy_loop(BLOCK_TURNS);
            for (written = 0; written < FIRST; written++)
                sample();
        }
        busy_loop(BLOCK_TURNS);
    }
    wr(R_MODE, 0);
    wr(R_VOLUME, 0);
    wr(R_CONTROL, 0);
}

void sound_test(const struct result *via1, const struct result *via2, int play, struct sound_result *r)
{
    uint8_t a, b;

    (void)via2;
    memset(r, 0, sizeof *r);
    r->via1 = (uint8_t)via1_usable(via1);
    bus_error = 0;
    wr(R_MODE, 0);                        /* the state at power on is not documented */
    a = try_cell(0x28);
    b = try_cell(0x00);
    if (bus_error || !(a & ~b & 0x28)) {
        r->flags = NO_ANSWER;
        return;
    }
    data_pins(r);
    if (r->zero | r->one) {
        r->flags |= DATA_FAIL;
        return;
    }
    address_pins(r);
    if (r->lines_bad) {
        r->flags |= LINES_FAIL;
        return;
    }
    if (play) {
        tone(r->via1);
        r->toned = 1;
    }
}

#define MAX_PINS    5

int sound_report(const struct sound_result *r)
{
    char found[48], line[64], *p;
    unsigned n, shown = 0, more = 0;

    if (r->flags & NO_ANSWER) {
        report_line("Sound UE10", "no answer", V_FAIL);
        return 1;
    }
    put_str(found, "memory");
    report_line("Sound UE10", found, r->flags ? V_FAIL : V_OK);

    if (r->pair & 0x80) {
        unsigned lo = r->pair & 7, hi = r->pair >> 3 & 7;

        p = put_str(line, "UE10 pins ");
        p = put_dec(p, data_pin[lo]);
        p = put_str(p, " and ");
        p = put_dec(p, data_pin[hi]);
        p = put_str(p, " (");
        p = put_str(p, data_name[lo]);
        p = put_str(p, ", ");
        p = put_str(p, data_name[hi]);
        put_str(p, ") move together");
        evidence(line);
        shown++;
    }
    for (n = 0; n < 8; n++) {
        int z = r->zero >> n & 1, o = r->one >> n & 1;
        const char *what;

        if (!z && !o)
            continue;
        if (z && o && (r->pair & 0x80) && (n == (r->pair & 7u) || n == (r->pair >> 3 & 7u)))
            continue;
        what = z && o ? ": does not follow writes"
             : z ? ": reads 0 whatever is written" : ": reads 1 whatever is written";
        if (shown < MAX_PINS) {
            pin_evidence("UE10", data_pin[n], data_name[n], what);
            shown++;
        } else {
            more++;
        }
    }
    for (n = 0; n < 12; n++) {
        if (!(r->lines_bad >> n & 1))
            continue;
        if (shown < MAX_PINS) {
            pin_evidence("UE10", addr_pin[n], addr_name[n], " has no effect");
            shown++;
        } else {
            more++;
        }
    }
    if (more) {
        p = put_str(line, "and ");
        p = put_dec(p, more);
        put_str(p, more == 1 ? " more pin" : " more pins");
        evidence(line);
    }
    if (r->flags & DATA_FAIL)
        evidence("not tested: address lines, tone");
    if (r->flags & LINES_FAIL)
        evidence("not tested: tone");
    if (r->toned)
        evidence("tone played: if none was heard, check UB10, UB11, J11");
    return r->flags != 0;
}
