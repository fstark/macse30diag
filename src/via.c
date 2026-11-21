/* via.c: the VIAs: their table entries, timers and interrupt test.
   See docs/m2-vias/VIAS_DESIGN.md, sections 2, 5.3 to 5.5. */
#include "diag.h"

/* Register n at base + n * 0x200: RS0-RS3 are A9-A12 (macii.cpp:504-505).
   MAME maps the VIAs at 0x50000000 and 0x50002000 with the F mirrored
   (macii.cpp:898-899); 0x50F0xxxx is said to be Apple's (design, unverified
   fact 1). The writes of set[] carry bits 3, 5, 7 only, and IER's. */
#define VIA_TABLE(NAME, POSITION, BASE, LEVEL)                                        \
    {                                                                       \
        .extra = via_interrupt, .name = NAME, .position = POSITION,            \
        .base = BASE, .stride = 0x200,                                      \
        .level = LEVEL, .walk_reg = 6, .far_reg = 8,                        \
        .set = { { 6, 0x28 }, { 7, 0x88 }, { 14, 0x87 } },                  \
        .lines = { { 0, 6, 7 }, { 1, 12, 14 }, { 2, 2, 6 }, { 2, 3, 7 },    \
                   { 3, 6, 14 } },                                          \
        .undo_reg = 14, .undo_value = 0x07,                                 \
    }

const struct chip via1_chip __attribute__((aligned(4))) = VIA_TABLE("VIA1", "UK12", 0x50F00000, 1);
const struct chip via2_chip __attribute__((aligned(4))) = VIA_TABLE("VIA2", "UK11", 0x50F02000, 2);

/* The timers' clock (design 5.4). LOOP_N turns of busy_loop give about
   VIA_TICKS counts in MAME; the board's count is checked against it, +-25%. */
#define LOOP_N      20000
#define VIA_TICKS   8011
const uint32_t via_ticks = VIA_TICKS;

/* The VIA clock in kHz, from a count over the loop: VIA_TICKS is 783.36 kHz
   (C7M/10, macii.cpp:1002). What the screen shows: a count means nothing to
   someone with the board in front of them. */
uint32_t via_khz(uint32_t t)
{
    return (t * 7834u / VIA_TICKS + 5) / 10;
}

/* A 16-bit counter: high, low, high again; if the high byte moved, the low
   byte again, with the second high. */
static uint32_t counter(const struct chip *c, unsigned lo, unsigned hi)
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
    r->t1 = 0xFFFF - counter(c, 4, 5);
    r->t2 = 0xFFFF - counter(c, 8, 9);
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
