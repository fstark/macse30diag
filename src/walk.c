/* walk.c: the register walk, for any chip of the table. It reaches a chip
   only through c->rd and c->wr, which go through the probes: a bus error
   anywhere is NO ANSWER. See docs/m2-vias/VIAS_DESIGN.md, sections 5.3 and
   6, and docs/m4-scc-scsi/SCC_SCSI_DESIGN.md, section 4. */
#include "diag.h"

static int bus_error;      /* a probe failed during this chip's walk */
static int last_reg;       /* the register the walk wrote last, or -1 */

static uint8_t rd(const struct chip *c, unsigned reg)
{
    int v = c->rd(c, reg);

    if (v < 0) {
        bus_error = 1;
        return 0;
    }
    return (uint8_t)v;
}

static void wr(const struct chip *c, unsigned reg, uint8_t v)
{
    if (c->wr(c, reg, v) < 0)
        bus_error = 1;
}

static unsigned lowest(uint8_t bits)
{
    unsigned n = 0;

    while (n < 7 && !(bits >> n & 1))
        n++;
    return n;
}

/* 1. Does it answer: a bus error, or no bit following a write, is NO ANSWER. */
static int answers(const struct chip *c)
{
    unsigned reg = c->walk_reg[lowest(c->probe_bits)];
    uint8_t a, b;

    wr(c, reg, c->probe_bits);
    wr(c, c->far_reg, 0x00);
    a = rd(c, reg);
    wr(c, reg, 0x00);
    wr(c, c->far_reg, c->probe_bits);
    b = rd(c, reg);
    return !bus_error && (a & ~b & c->probe_bits) != 0;
}

/* 2. Register lines: a line has no effect when two registers that differ in
   it read alike; a chip may add its own check. */
static uint8_t register_lines(const struct chip *c)
{
    uint8_t bad = 0;
    unsigned i;

    for (i = 0; i < c->nset; i++)
        wr(c, c->set[i].reg, c->set[i].value);
    for (i = 0; i < c->nlines; i++)
        if (rd(c, c->lines[i].a) == rd(c, c->lines[i].b))
            bad |= (uint8_t)(1 << c->lines[i].line);
    if (c->line_check)
        bad |= c->line_check(c);
    for (i = 0; i < c->nundo; i++)
        wr(c, c->undo[i].reg, c->undo[i].value);
    return bad;
}

/* Back to 0 the register the walk wrote last: two registers never hold walk
   values at once (on the SCSI chip, target mode only with TCR at 0). */
static void leave_reg(const struct chip *c)
{
    if (last_reg >= 0)
        wr(c, (unsigned)last_reg, 0);
    last_reg = -1;
}

/* One write of the walk: v to bit n's register, the opposite to far_reg;
   then the register read back. */
static uint8_t try_bit(const struct chip *c, unsigned n, uint8_t v)
{
    if (last_reg != c->walk_reg[n])
        leave_reg(c);
    last_reg = c->walk_reg[n];
    wr(c, c->walk_reg[n], v);
    wr(c, c->far_reg, (uint8_t)~v);
    return rd(c, c->walk_reg[n]);
}

/* 3. Data lines: a walking 1 and a walking 0, each in the register that can
   hold that bit, written with only the bits it may hold; then the pair (as
   M1's video RAM). */
static void data_lines(const struct chip *c, struct result *r)
{
    unsigned n, m;

    for (n = 0; n < 8; n++) {
        uint8_t bit = (uint8_t)(1 << n);

        if (!(try_bit(c, n, bit) & bit))
            r->zero |= bit;
        if (try_bit(c, n, (uint8_t)(c->walk_mask[n] & ~bit)) & bit)
            r->one |= bit;
    }
    for (m = 0; m < 8 && !r->pair; m++) {
        unsigned found = 0, follows = 0;

        if (!((r->zero & r->one) >> m & 1))
            continue;
        for (n = 0; n < 8; n++) {
            uint8_t bit = (uint8_t)(1 << n);

            if (n == m || !(c->walk_mask[m] & bit))
                continue;
            if (!(try_bit(c, m, bit) >> m & 1))
                continue;
            if (try_bit(c, m, (uint8_t)(c->walk_mask[m] & ~bit)) >> m & 1)
                continue;
            found = n;
            follows++;
        }
        if (follows == 1)
            r->pair = (uint8_t)(0x80 | (found < m ? found | m << 3 : m | found << 3));
    }
    leave_reg(c);
}

void walk(const struct chip *c, struct result *r)
{
    memset(r, 0, sizeof *r);
    bus_error = 0;
    last_reg = -1;
    if (!answers(c)) {
        r->flags = NO_ANSWER;
        return;
    }
    r->lines_bad = register_lines(c);
    if (bus_error) {
        r->flags = NO_ANSWER;
        return;
    }
    if (r->lines_bad) {
        r->flags |= LINES_FAIL;
        return;
    }
    data_lines(c, r);
    if (bus_error) {
        r->flags = NO_ANSWER;
        return;
    }
    if (r->zero | r->one)
        r->flags |= DATA_FAIL;
}

/* The chip's line and its evidence lines. */
int chip_report(const struct chip *c, const struct result *r)
{
    char found[48], name[20], *p;
    const char *verdict = r->flags ? V_FAIL : V_OK;

    c->found(c, r, found);
    if (r->flags & NO_ANSWER)
        put_str(found, "no answer");
    p = put_str(name, c->name);         /* "VIA1 UK12": the board prints the position */
    p = put_str(p, " ");
    put_str(p, c->position);
    report_line(name, found, verdict);
    if (r->flags & NO_ANSWER)
        return 1;
    walk_evidence(c, r);
    if (c->more)
        c->more(c, r);
    return r->flags != 0;
}

/* The walk's evidence lines: register lines, data lines, and what they leave
   untested. */
void walk_evidence(const struct chip *c, const struct result *r)
{
    char line[64], *p;
    unsigned n;

    for (n = 0; n < 4; n++) {
        if (!(r->lines_bad >> n & 1))
            continue;
        p = put_str(line, "register line ");
        p = put_str(p, c->line_names[n]);
        put_str(p, " has no effect");
        evidence(line);
    }
    if (r->flags & LINES_FAIL) {
        p = put_str(line, "not tested: data lines");
        if (*c->untested) {
            p = put_str(p, ", ");
            put_str(p, c->untested);
        }
        evidence(line);
    }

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
    if ((r->flags & DATA_FAIL) && *c->untested) {
        p = put_str(line, "not tested: ");
        put_str(p, c->untested);
        evidence(line);
    }
}

