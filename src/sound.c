/* sound.c: the sound chip (Apple Sound Chip, UE10): its memory and data and
   address pins, a register, its interrupt to VIA2, its sample rate against
   VIA1, and a tone for the person at the board.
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

#define POLLS       60000       /* reads of the status: more than 60 ms */
#define DRAIN       23501       /* 30 ms of VIA1 timer 2 (783.36 kHz) */
#define SAMPLES     512         /* between two half-empty points */
#define EXPECTED    2225        /* 22.25 kHz in 10 Hz units (Guide p.400) */

enum { RATE_NONE, RATE_NEEDS_VIA1, RATE_NO_SAMPLE, RATE_OFF };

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

/* Wait for one of the status bits: each read clears them. */
static int wait_status(uint8_t bits)
{
    unsigned i;

    for (i = 0; i < POLLS; i++)
        if (rd(R_STATUS) & bits)
            return 1;
    return 0;
}

static uint32_t t2(void)
{
    return via_counter(&via1_chip, 8, 9);
}

/* 30 ms for the FIFO to drain, on VIA1's timer 2 when it can be used, and
   at most POLLS reads either way. */
static void drain(int timed)
{
    uint32_t start = timed ? t2() : 0;
    unsigned i;

    for (i = 0; i < POLLS; i++) {
        (void)rd(0x800);                  /* brings MAME's chip up to date (asc.cpp:309) */
        if (timed && ((start - t2()) & 0xFFFF) >= DRAIN)
            break;
    }
}

static void fill(unsigned n, uint8_t v)
{
    while (n--)
        wr(0, v);
}

/* The interrupt and the sample rate: FIFO mode, silence ($80) at volume 0.
   512 samples pass between two half-empty points, whatever the speed of the
   writes, so the rate needs no calibration. */
static void interrupt_rate(const struct result *via1, const struct result *via2, struct sound_result *r)
{
    volatile uint8_t *ifr2 = chip_reg(&via2_chip, 13);
    int timed = via1_usable(via1), flagged = via2_usable(via2);
    uint32_t c1 = 0, c2, d;

    if (flagged)
        *ifr2 = 0x10;
    (void)rd(R_STATUS);
    wr(R_VOLUME, 0);
    wr(R_CONTROL, 0);
    wr(R_RATE, 0);
    wr(R_MODE, 1);
    fill(0x3FE, 0x80);
    (void)rd(R_STATUS);                   /* a real chip flags empty and half at start (asc.cpp:647-654) */
    if (flagged)
        *ifr2 = 0x10;
    if (timed) {
        *chip_reg(&via1_chip, 8) = 0xFF;
        *chip_reg(&via1_chip, 9) = 0xFF;
    }
    if (!wait_status(0x01)) {
        r->rate_why = RATE_NO_SAMPLE;
        goto done;
    }
    if (timed)
        c1 = t2();
    if (flagged) {
        if (!(*ifr2 & 0x10))
            r->irq_why = IRQ_NEVER;
        *ifr2 = 0x10;
    }
    fill(0x200, 0x80);                    /* the count was 0x1FE or less: 0x3FE at most */
    if (!wait_status(0x01)) {
        r->rate_why = RATE_NO_SAMPLE;
        goto done;
    }
    if (timed) {
        c2 = t2();
        d = (c1 - c2) & 0xFFFF;
        if (d == 0) {
            r->rate_why = RATE_NO_SAMPLE;
        } else {
            r->rate10 = ((uint32_t)SAMPLES * 78336u + d / 2) / d;
            if (r->rate10 < EXPECTED * 95 / 100 || r->rate10 > EXPECTED * 105 / 100)
                r->rate_why = RATE_OFF;
        }
    } else {
        r->rate_why = RATE_NEEDS_VIA1;
    }
done:
    drain(timed);
    wr(R_MODE, 0);
    if (flagged)
        *ifr2 = 0x10;
    if (!timed && r->rate_why == RATE_NONE)
        r->rate_why = RATE_NEEDS_VIA1;
    if (r->rate_why == RATE_NO_SAMPLE || r->rate_why == RATE_OFF)
        r->flags |= TIMERS_FAIL;
    if (r->irq_why)
        r->flags |= IRQ_FAIL;
}

/* The tone: a square wave of about 1 kHz (11 samples at $C0, 11 at $40) on
   both channels for about 345 ms, at volume 3 of 7, then silence. */
static void tone(int timed)
{
    unsigned phase = 0, block, i;
    uint8_t v;

    wr(R_MODE, 0);
    wr(R_VOLUME, 0x60);
    wr(R_RATE, 0);
    wr(R_CONTROL, 0x02);                  /* stereo: FIFO B at 0x400 */
    wr(R_FIFOMODE, 0x80);                 /* clears the FIFO on the real chip */
    (void)rd(R_STATUS);
    wr(R_MODE, 1);
    for (block = 0; block < 16; block++) {
        unsigned n = block == 0 ? 0x3FE : 0x200;

        if (block > 0 && !wait_status(0x05))
            break;
        for (i = 0; i < n; i++) {
            v = block >= 14 ? 0x80 : (phase < 11 ? 0xC0 : 0x40);
            if (++phase == 22)
                phase = 0;
            wr(0, v);
            wr(0x400, v);
        }
        if (block == 0)
            (void)rd(R_STATUS);           /* the start flags */
    }
    drain(timed);
    wr(R_MODE, 0);
    wr(R_VOLUME, 0);
    wr(R_CONTROL, 0);
}

void sound_test(const struct result *via1, const struct result *via2, int play, struct sound_result *r)
{
    uint8_t a, b;

    memset(r, 0, sizeof *r);
    r->via1 = (uint8_t)via1_usable(via1);
    r->via2 = (uint8_t)via2_usable(via2);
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
    interrupt_rate(via1, via2, r);
    if (bus_error) {
        r->flags = NO_ANSWER;
        return;
    }
    if (play && !r->flags) {
        tone(r->via1);
        r->toned = 1;
    }
}

/* "22.3": a rate in 10 Hz units, to 100 Hz. Finer would flicker: MAME's
   22 257 Hz is 2 Hz from the 22.255 boundary, and the measure moves by a few
   VIA counts from run to run. */
static char *put_khz(char *p, uint32_t v10)
{
    uint32_t v = (v10 + 5) / 10;

    p = put_dec(p, v / 10);
    p = put_str(p, ".");
    return put_dec(p, v % 10);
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
    p = put_str(found, "memory");
    if (r->via2)
        p = put_str(p, ", interrupt");
    if (r->via1) {
        p = put_str(p, ", sample rate");
        if (r->rate10) {
            p = put_str(p, " ");
            p = put_khz(p, r->rate10);
            put_str(p, " kHz");
        }
    }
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
    if (r->flags & DATA_FAIL) {
        evidence("not tested: address lines, interrupt, sample rate");
        return 1;
    }
    if (r->flags & LINES_FAIL) {
        evidence("not tested: interrupt, sample rate");
        return 1;
    }
    if (r->rate_why == RATE_NO_SAMPLE) {
        evidence("plays no sample: check its clock, UE10 pin 14 (C16M)");
        evidence("not tested: interrupt, sample rate");
        return 1;
    }
    if (r->irq_why == IRQ_NEVER)
        evidence("interrupt never arrives: UE10 pin 13 to UK11 pin 19 (CB1)");
    if (r->rate_why == RATE_OFF) {
        p = put_str(line, "sample rate ");
        p = put_khz(p, r->rate10);
        put_str(p, " kHz, expected 22.3 kHz");
        evidence(line);
    }
    if (!r->via2)
        evidence("not tested: interrupt, needs VIA2");
    if (!r->via1)
        evidence("not tested: sample rate, needs VIA1");
    if (r->toned)
        evidence("tone played: if none was heard, check UB10, UB11, J11");
    return r->flags != 0;
}
