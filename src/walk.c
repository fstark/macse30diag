/* walk.c: the register walk, for any chip of the table.
   See docs/m2-vias/VIAS_DESIGN.md, sections 5.3 and 6. */
#include "diag.h"

#define PROBE_BITS 0x28     /* bits 3 and 5: away from the dangerous pins */

/* 1. Does it answer: a bus error, or no bit following a write, is NO ANSWER. */
static int answers(const struct chip *c)
{
    volatile uint8_t *w = chip_reg(c, c->walk_reg);
    volatile uint8_t *f = chip_reg(c, c->far_reg);
    int a, b;

    if (probe_write8(w, PROBE_BITS) < 0 || probe_write8(f, 0x00) < 0)
        return 0;
    a = probe_read8(w);
    if (a < 0 || probe_write8(w, 0x00) < 0 || probe_write8(f, PROBE_BITS) < 0)
        return 0;
    b = probe_read8(w);
    if (b < 0)
        return 0;
    return (a & ~b & PROBE_BITS) != 0;
}

/* 2. Register lines: a line has no effect when two registers that differ in
   it read alike. */
static uint8_t register_lines(const struct chip *c)
{
    uint8_t bad = 0;
    unsigned i;

    for (i = 0; i < sizeof c->set / sizeof c->set[0]; i++)
        *chip_reg(c, c->set[i].reg) = c->set[i].value;
    for (i = 0; i < sizeof c->lines / sizeof c->lines[0]; i++)
        if (*chip_reg(c, c->lines[i].a) == *chip_reg(c, c->lines[i].b))
            bad |= (uint8_t)(1 << c->lines[i].line);
    *chip_reg(c, c->undo_reg) = c->undo_value;
    return bad;
}

/* 3. Data lines: a walking 1 and a walking 0, the opposite to far_reg
   between the write and the read, then the pair (as M1's video RAM). */
static void data_lines(const struct chip *c, struct result *r)
{
    volatile uint8_t *w = chip_reg(c, c->walk_reg);
    volatile uint8_t *f = chip_reg(c, c->far_reg);
    unsigned n, m;

    for (n = 0; n < 8; n++) {
        uint8_t bit = (uint8_t)(1 << n);

        *w = bit;
        *f = (uint8_t)~bit;
        if (!(*w & bit))
            r->zero |= bit;
        *w = (uint8_t)~bit;
        *f = bit;
        if (*w & bit)
            r->one |= bit;
    }
    for (m = 0; m < 8 && !r->pair; m++) {
        unsigned found = 0, follows = 0;

        if (!((r->zero & r->one) >> m & 1))
            continue;
        for (n = 0; n < 8; n++) {
            uint8_t bit = (uint8_t)(1 << n);

            if (n == m)
                continue;
            *w = bit;
            *f = (uint8_t)~bit;
            if (!(*w >> m & 1))
                continue;
            *w = (uint8_t)~bit;
            *f = bit;
            if (*w >> m & 1)
                continue;
            found = n;
            follows++;
        }
        if (follows == 1)
            r->pair = (uint8_t)(0x80 | (found < m ? found | m << 3 : m | found << 3));
    }
}

void walk(const struct chip *c, struct result *r)
{
    memset(r, 0, sizeof *r);
    if (!answers(c)) {
        r->flags = NO_ANSWER;
        return;
    }
    r->lines_bad = register_lines(c);
    if (r->lines_bad) {
        r->flags |= LINES_FAIL;
        return;
    }
    data_lines(c, r);
    if (r->zero | r->one)
        r->flags |= DATA_FAIL;
}

/* The chip's line and its evidence lines. */
int chip_report(const struct chip *c, const struct result *r)
{
    char line[64], found[40], *p;
    const char *verdict = V_OK;
    char name[20];
    unsigned n;

    if (r->flags & NO_ANSWER)
        verdict = V_FAIL;
    else if (r->flags)
        verdict = V_FAIL;
    if (r->t2 >= 16) {
        p = put_str(found, "registers, interrupt, clock ");
        p = put_dec(p, via_khz(r->t2));
        put_str(p, " kHz");
    } else {
        put_str(found, "registers, timers, interrupt");
    }
    if (r->flags & NO_ANSWER)
        put_str(found, "no answer");
    p = put_str(name, c->name);         /* "VIA1 UK12": the board prints the position */
    p = put_str(p, " ");
    put_str(p, c->position);
    report_line(name, found, verdict);
    if (r->flags & NO_ANSWER)
        return 1;

    for (n = 0; n < 4; n++) {
        if (!(r->lines_bad >> n & 1))
            continue;
        p = put_str(line, "register line RS");
        p = put_dec(p, n);
        put_str(p, " has no effect");
        evidence(line);
    }
    if (r->flags & LINES_FAIL)
        evidence("not tested: data lines, timers, interrupt");

    if (r->pair & 0x80) {
        p = put_str(line, "data bits ");
        p = put_dec(p, r->pair & 7);
        p = put_str(p, " and ");
        p = put_dec(p, r->pair >> 3 & 7);
        put_str(p, " move together");
        evidence(line);
    }
    for (n = 0; n < 8; n++) {
        if ((r->zero >> n & 1) && !(r->one >> n & 1)) {
            p = put_str(line, "data bit ");
            p = put_dec(p, n);
            put_str(p, " reads 0 whatever is written");
            evidence(line);
        }
    }
    for (n = 0; n < 8; n++) {
        if ((r->one >> n & 1) && !(r->zero >> n & 1)) {
            p = put_str(line, "data bit ");
            p = put_dec(p, n);
            put_str(p, " reads 1 whatever is written");
            evidence(line);
        }
    }
    for (n = 0; n < 8; n++) {
        if ((r->zero & r->one) >> n & 1) {
            if ((r->pair & 0x80) && (n == (r->pair & 7u) || n == (r->pair >> 3 & 7u)))
                continue;
            p = put_str(line, "data bit ");
            p = put_dec(p, n);
            put_str(p, " does not follow writes");
            evidence(line);
        }
    }
    if (r->flags & DATA_FAIL)
        evidence("not tested: timers, interrupt");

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

    return r->flags != 0;
}
