/* ram.c: step 5, main RAM: the overlay off, the banks found and sized, their
   data and address lines. See docs/m3-ram/RAM_DESIGN.md, sections 5 and 6. */
#include "diag.h"

#define MB              0x100000u
#define P_LONG          0xAAAAAAAAu
#define Q_LONG          0x55555555u
static const char *const simm_size[4] = { "256K", "1M", "4M", "16M" };

static volatile uint32_t *at(uint32_t a)
{
    return (volatile uint32_t *)a;
}

/* One write and one read through the probes; a bus error reads as ~v, so that
   no bit follows. */
static uint32_t wr(uint32_t a, uint32_t v, uint32_t far, uint32_t fv)
{
    uint32_t r;

    if (probe_write32(at(a), v) < 0 || probe_write32(at(far), fv) < 0
        || probe_read32(at(a), &r) < 0)
        return ~v;
    return r;
}

/* 5.1: PA6-7 of VIA2 carry the code once DDRA has them as outputs. */
static void set_code(unsigned c)
{
    *chip_reg(&via2_chip, 15) = (uint8_t)(c << 6);
}

/* 5.2: the data lines at base, the opposite next door; then the pair. */
static void bank_data(struct bank *b)
{
    uint32_t base = b->base;
    unsigned n, m;

    for (n = 0; n < 32; n++) {
        uint32_t bit = 1u << n;

        if (!(wr(base, bit, base + 4, ~bit) & bit))
            b->zero |= bit;
        if (wr(base, ~bit, base + 4, bit) & bit)
            b->one |= bit;
    }
    b->present = (b->zero | b->one) != 0xFFFFFFFFu;
    for (m = 0; m < 32 && b->present && !b->has_pair; m++) {
        unsigned found = 0, follows = 0;

        if (!((b->zero & b->one) >> m & 1))
            continue;
        for (n = 0; n < 32; n++) {
            uint32_t bit = 1u << n;

            if (n == m)
                continue;
            if (!(wr(base, bit, base + 4, ~bit) >> m & 1))
                continue;
            if (wr(base, ~bit, base + 4, bit) >> m & 1)
                continue;
            found = n;
            follows++;
        }
        if (follows == 1) {
            b->has_pair = 1;
            b->pair_lo = (uint8_t)(found < m ? found : m);
            b->pair_hi = (uint8_t)(found < m ? m : found);
        }
    }
}

static uint32_t good(const struct bank *b)
{
    return ~(b->zero | b->one);
}

/* 5.3: RAM answers, distinct from base, at base + 2^k for k = 20 .. 2c+19. */
static int check(const struct bank *b, unsigned c)
{
    uint32_t g = good(b), r;
    unsigned k, top = 2 * c + 19;

    for (k = 20; k <= top; k++)
        if (probe_write32(at(b->base + (1u << k)), P_LONG) < 0)
            return 0;
    if (probe_write32(at(b->base), Q_LONG) < 0)
        return 0;
    for (k = 20; k <= top; k++) {
        if (probe_read32(at(b->base + (1u << k)), &r) < 0)
            return 0;
        if ((r ^ P_LONG) & g)
            return 0;
    }
    return 1;
}

static int via_ok(const struct result *r)
{
    return !(r->flags & (NO_ANSWER | LINES_FAIL | DATA_FAIL));
}

/* The step, with the instruction cache on (design 5.3): ram_test wraps it. */
static void ram_step(struct ram_result *r)
{
    struct bank *a = &r->a, *b = &r->b;
    uint32_t v;
    int c, d;

    /* 5.1: the overlay off (VIA1 PA4 low), then PA6-7 of VIA2 as outputs.
       Register 15 is ORA without handshake; no step before writes ORA. */
    *chip_reg(&via1_chip, 15) = 0x00;
    *chip_reg(&via1_chip, 3) |= 0x10;
    set_code(0);
    *chip_reg(&via2_chip, 3) = 0xC0;

    /* Bank A: 0 to 1M is bank A under any code. */
    a->base = 0;
    bank_data(a);
    if (!a->present)
        return;
    for (c = 3; c > 0; c--) {
        set_code((unsigned)c);
        if (check(a, (unsigned)c))
            break;
    }
    set_code((unsigned)c);
    a->code = (uint8_t)c;
    a->size = MB << (2 * c);

    /* Bank B, where bank A ends; a mirror of bank A is no bank B. */
    b->base = a->size;
    if (probe_write32(at(0), P_LONG) < 0 || probe_write32(at(b->base), ~P_LONG) < 0
        || probe_read32(at(0), &v) < 0 || ((v ^ P_LONG) & good(a)))
        return;
    bank_data(b);
    if (!b->present)
        return;
    for (d = c; d > 0; d--)
        if (check(b, (unsigned)d))
            break;
    b->code = (uint8_t)d;
    b->size = MB << (2 * d);
}

void ram_test(const struct result *v1, const struct result *v2, struct ram_result *r)
{
    memset(r, 0, sizeof *r);
    if (!via_ok(v1))
        r->needs |= 1;
    if (!via_ok(v2))
        r->needs |= 2;
    if (r->needs)
        return;
    icache(1);
    ram_step(r);
    icache(0);
}

/* "A: 4 x 1M", "B: empty" */
static char *put_bank(char *p, const char *name, const struct bank *b)
{
    p = put_str(p, name);
    if (!b->present)
        return put_str(p, "empty");
    p = put_str(p, "4 x ");
    return put_str(p, simm_size[b->code]);
}

int ram_report(const struct ram_result *r)
{
    char found[48], *p;
    int fail;

    if (r->needs) {
        p = put_str(found, "needs ");
        if (r->needs & 1)
            p = put_str(p, "VIA1");
        if (r->needs == 3)
            p = put_str(p, " and ");
        if (r->needs & 2)
            put_str(p, "VIA2");
        report_line("Main RAM", found, "SKIPPED");
        return 0;
    }
    if (!r->a.present) {
        report_line("Main RAM", "A: none", "FAIL");
        evidence("Bank A: no SIMM answers");
        evidence("not tested: bank B");
        return 1;
    }
    p = put_bank(found, "A: ", &r->a);
    p = put_str(p, "   ");
    put_bank(p, "B: ", &r->b);
    fail = 0;   /* phase 2 of M3: the evidence comes in phases 3 and 4 */
    report_line("Main RAM", found, fail ? "FAIL" : "OK");
    return fail;
}
