/* via.c: the VIAs: their table entries, timers and interrupt test.
   See docs/m2-vias/VIAS_DESIGN.md, sections 2, 5.3 to 5.5. */
#include "diag.h"

/* Register n at base + n * 0x200: RS0-RS3 are A9-A12 (macii.cpp:504-505).
   Byte accesses through the probes. */
static int via_rd(const struct chip *c, unsigned reg)
{
    return probe_read8(chip_reg(c, reg));
}

static int via_wr(const struct chip *c, unsigned reg, uint8_t v)
{
    return probe_write8(chip_reg(c, reg), v);
}

static void via_found(const struct chip *c, const struct result *r, char *out);
static void via_more(const struct chip *c, const struct result *r);

/* MAME maps the VIAs at 0x50000000 and 0x50002000 with the F mirrored
   (macii.cpp:898-899); 0x50F0xxxx is said to be Apple's (design, unverified
   fact 1). Every data bit is walked in register 6 (T1 latch low), the
   opposite to register 8 (T2 latch low). The writes of set[] carry bits 3, 5,
   7 only, and IER's. */
#define VIA_TABLE(NAME, POSITION, BASE, LEVEL)                                  \
    {                                                                       \
        .extra = via_interrupt, .name = NAME, .position = POSITION,         \
        .rd = via_rd, .wr = via_wr, .found = via_found, .more = via_more,   \
        .base = BASE, .stride = 0x200, .level = LEVEL,                      \
        .walk_reg = { 6, 6, 6, 6, 6, 6, 6, 6 },                             \
        .walk_mask = { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF },    \
        .far_reg = 8, .probe_bits = 0x28,                                   \
        .nset = 3, .nlines = 5, .nundo = 1,                                 \
        .set = { { 6, 0x28 }, { 7, 0x88 }, { 14, 0x87 } },                  \
        .lines = { { 0, 6, 7 }, { 1, 12, 14 }, { 2, 2, 6 }, { 2, 3, 7 },    \
                   { 3, 6, 14 } },                                          \
        .undo = { { 14, 0x07 } },                                           \
        .line_names = { "RS0", "RS1", "RS2", "RS3" },                       \
        .untested = "timers, interrupt",                                    \
    }

const struct chip via1_chip __attribute__((aligned(4))) = VIA_TABLE("VIA1", "UK12", 0x50F00000, 1);
const struct chip via2_chip __attribute__((aligned(4))) = VIA_TABLE("VIA2", "UK11", 0x50F02000, 2);

/* The timers' clock (design 5.4). LOOP_N turns of busy_loop give about
   VIA_TICKS counts in MAME; the board's count is checked against it, +-25%. */
#define LOOP_N      20000
#define VIA_TICKS   8025
const uint32_t via_ticks = VIA_TICKS;

/* The VIA clock in kHz, from a count over the loop: VIA_TICKS is 783.36 kHz
   (C7M/10, macii.cpp:1002). What the screen shows: a count means nothing to
   someone with the board in front of them. */
uint32_t via_khz(uint32_t t)
{
    return (t * 7834u / VIA_TICKS + 5) / 10;
}

/* What later tests need of a VIA (docs/m5-rest/REST_DESIGN.md, section 4):
   VIA1 for its ports and its timer 2, VIA2 for its flags. */
int via1_usable(const struct result *r)
{
    return r && !(r->flags & (NO_ANSWER | LINES_FAIL | DATA_FAIL | T2_STOPPED));
}

int via2_usable(const struct result *r)
{
    return r && !(r->flags & (NO_ANSWER | LINES_FAIL | DATA_FAIL));
}

/* A 16-bit counter: high, low, high again; if the high byte moved, the low
   byte again, with the second high. */
uint32_t via_counter(const struct chip *c, unsigned lo, unsigned hi)
{
    uint8_t h1 = *chip_reg(c, hi);
    uint8_t l = *chip_reg(c, lo);
    uint8_t h2 = *chip_reg(c, hi);

    if (h1 != h2)
        l = *chip_reg(c, lo);
    return (uint32_t)(h2 << 8 | l);
}

/* One VIA on its own: both timers from 0xFFFF, the loop, both read. T1 is
   one-shot and ACR is 0, so PB7 is not driven. */
static void time_one(const struct chip *c, struct result *r)
{
    *chip_reg(c, 4) = 0xFF;
    *chip_reg(c, 5) = 0xFF;
    *chip_reg(c, 8) = 0xFF;
    *chip_reg(c, 9) = 0xFF;
    busy_loop(LOOP_N);
    r->t1 = 0xFFFF - via_counter(c, 4, 5);
    r->t2 = 0xFFFF - via_counter(c, 8, 9);
}

static uint32_t diff(uint32_t a, uint32_t b)
{
    return a > b ? a - b : b - a;
}

/* The checks on one VIA's counts; 0 when they pass. */
static void check_one(struct result *r)
{
    if (r->t1 < 16)
        r->timer_why |= WHY_T1_STOPPED;
    if (r->t2 < 16)
        r->flags |= T2_STOPPED;
    if (r->timer_why || (r->flags & T2_STOPPED))
        ;
    else if (diff(r->t1, r->t2) > r->t2 / 64)
        r->timer_why = WHY_DISAGREE;
    else if (r->t2 < VIA_TICKS * 3 / 4 || r->t2 > VIA_TICKS * 5 / 4)
        r->timer_why = WHY_RATE;
    if (r->timer_why || (r->flags & T2_STOPPED))
        r->flags |= TIMERS_FAIL;
}

void via_timers(const struct chip *a, struct result *ra, const struct chip *b, struct result *rb)
{
    int ta = !ra->flags, tb = !rb->flags;

    if (ta)
        time_one(a, ra);
    if (tb)
        time_one(b, rb);
    if (ta)
        check_one(ra);
    if (tb)
        check_one(rb);
    /* Both count the same clock: their counts must agree too. */
    if (ta && tb && !ra->flags && !rb->flags && diff(ra->t2, rb->t2) > ra->t2 / 64) {
        ra->timer_why = rb->timer_why = WHY_OTHER_VIA;
        ra->flags |= TIMERS_FAIL;
        rb->flags |= TIMERS_FAIL;
        ra->other = rb->t2;
        ra->other_name = b->name;
        rb->other = ra->t2;
        rb->other_name = a->name;
    }
}

/* The interrupt (design 5.5): first with T2's flag set but not enabled (an
   interrupt then is stuck on), then enabled (it must come, at the VIA's
   level). Each wait is POLLS reads of a VIA register at most. */
#define POLLS 2000

void via_interrupt(const struct chip *c, struct result *r)
{
    volatile uint8_t *ier = chip_reg(c, 14);
    volatile uint8_t *ifr = chip_reg(c, 13);
    uint8_t mine = (uint8_t)(1 << c->level);
    uint8_t seen, stuck;
    unsigned i, n;

    if (r->flags & (NO_ANSWER | LINES_FAIL | DATA_FAIL | T2_STOPPED))
        return;

    *ier = 0x7F;
    *ifr = 0x7F;
    irq_count = 0;
    irq_levels = 0;
    *chip_reg(c, 8) = 0x40;
    *chip_reg(c, 9) = 0x00;
    for (i = 0; i < POLLS && !(*ifr & 0x20); i++)
        ;
    set_ipl(0);
    busy_loop(LOOP_N / 64);
    set_ipl(7);
    stuck = irq_levels & mine;

    *ifr = 0x7F;
    irq_count = 0;
    irq_levels = 0;
    *ier = 0xA0;
    set_ipl(0);
    *chip_reg(c, 8) = 0x40;
    *chip_reg(c, 9) = 0x00;
    for (i = 0; i < POLLS && !(irq_levels & mine); i++)
        (void)*ifr;
    set_ipl(7);
    seen = irq_levels;
    *ier = 0x7F;
    *ifr = 0x7F;

    if (stuck) {
        r->irq_why = IRQ_STUCK;
    } else if (!(seen & mine)) {
        r->irq_why = IRQ_NEVER;
        for (n = 1; n < 8; n++) {
            if (seen >> n & 1) {
                r->irq_why = IRQ_LEVEL;
                r->irq_level = (uint8_t)n;
                break;
            }
        }
    }
    if (r->irq_why)
        r->flags |= IRQ_FAIL;
}

/* What the VIA's line shows: its clock, once its timers were measured. */
static void via_found(const struct chip *c, const struct result *r, char *out)
{
    char *p;

    (void)c;
    if (r->t2 >= 16) {
        p = put_str(out, "registers, interrupt, clock ");
        p = put_dec(p, via_khz(r->t2));
        put_str(p, " kHz");
    } else {
        put_str(out, "registers, timers, interrupt");
    }
}

/* The VIA's own evidence lines: its timers and its interrupt. */
static void via_more(const struct chip *c, const struct result *r)
{
    char line[64], *p;

    if (r->timer_why & WHY_T1_STOPPED)
        evidence("timer 1 does not count");
    if (r->flags & T2_STOPPED)
        evidence("timer 2 does not count");
    if (r->timer_why & WHY_DISAGREE) {
        p = put_str(line, "timer 1 at ");
        p = put_dec(p, via_khz(r->t1));
        p = put_str(p, " kHz, timer 2 at ");
        p = put_dec(p, via_khz(r->t2));
        put_str(p, " kHz");
        evidence(line);
    }
    if (r->timer_why & WHY_RATE) {
        p = put_str(line, "clock ");
        p = put_dec(p, via_khz(r->t2));
        p = put_str(p, " kHz, expected ");
        p = put_dec(p, via_khz(via_ticks));
        put_str(p, " kHz");
        evidence(line);
    }
    if (r->timer_why & WHY_OTHER_VIA) {
        p = put_str(line, "clock ");
        p = put_dec(p, via_khz(r->t2));
        p = put_str(p, " kHz, ");
        p = put_str(p, r->other_name);
        p = put_str(p, "'s ");
        p = put_dec(p, via_khz(r->other));
        put_str(p, " kHz");
        evidence(line);
    }
    if (r->flags & T2_STOPPED)
        evidence("not tested: interrupt");

    if (r->irq_why == IRQ_STUCK)
        evidence("interrupt stuck on");
    if (r->irq_why == IRQ_NEVER)
        evidence("interrupt never arrives");
    if (r->irq_why == IRQ_LEVEL) {
        p = put_str(line, "interrupt arrives at level ");
        p = put_dec(p, r->irq_level);
        p = put_str(p, ", expected ");
        put_dec(p, c->level);
        evidence(line);
    }

}
