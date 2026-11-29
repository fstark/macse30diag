/* ram.c: step 5, main RAM: the overlay off, the banks found and sized, their
   data and address lines. See docs/m3-ram/RAM_DESIGN.md, sections 5 and 6. */
#include "diag.h"

#define MB              0x100000u
#define P_LONG          0xAAAAAAAAu
#define Q_LONG          0x55555555u
#define LINES_SHOWN     4

static const char *const sockets[2][4] = {
    { "SIMM3A", "SIMM3B", "SIMM4A", "SIMM4B" },     /* bank A: D0-7 ... D24-31 */
    { "SIMM1A", "SIMM1B", "SIMM2A", "SIMM2B" },     /* bank B */
};
/* As the board and the modules say: the board prints SIMM1 to SIMM4, one
   label per pair of sockets; bank A is SIMM3+4, bank B SIMM1+2. A SIMM's
   size as it is sold. */
static const char *const bank_name[2] = { "SIMM3+4: ", "SIMM1+2: " };
static const char *const simm_size[4] = { "256K", "1MB", "4MB", "16MB" };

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

/* Through the probes: a bus error reads as the opposite of what is expected. */
static void put(uint32_t a, uint32_t v)
{
    (void)probe_write32(at(a), v);
}

static uint32_t get(uint32_t a, uint32_t expected)
{
    uint32_t r;

    return probe_read32(at(a), &r) < 0 ? ~expected : r;
}

/* 5.4: the address lines of a bank, compared on its good bits. */
static void bank_lines(struct bank *b)
{
    uint32_t g = good(b), base = b->base;
    unsigned k, top = 0;

    while ((1u << (top + 1)) < b->size)
        top++;                          /* the highest line inside the bank */
    for (k = 2; k <= top; k++)
        put(base + (1u << k), P_LONG);
    put(base, Q_LONG);
    for (k = 2; k <= top; k++)
        if ((get(base + (1u << k), P_LONG) ^ P_LONG) & g)
            b->lines_bad |= 1u << k;
    put(base, P_LONG);
    for (k = 2; k <= top; k++) {
        put(base + (1u << k), Q_LONG);
        if ((get(base, P_LONG) ^ P_LONG) & g)
            b->lines_bad |= 1u << k;
        put(base + (1u << k), P_LONG);
    }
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
    bank_lines(a);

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
    bank_lines(b);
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

/* "SIMM3+4: 4 x 1MB", "SIMM1+2: empty" */
static char *put_bank(char *p, const char *name, const struct bank *b)
{
    p = put_str(p, name);
    if (!b->present)
        return put_str(p, "empty");
    p = put_str(p, "4 x ");
    return put_str(p, simm_size[b->code]);
}

static int bank_fault(const struct bank *b)
{
    return b->present && (b->zero || b->one || b->lines_bad);
}

static char *put_list(char *p, uint32_t bits, unsigned lane)
{
    unsigned n, first = 1;

    for (n = 0; n < 8; n++) {
        if (!(bits >> (8 * lane + n) & 1))
            continue;
        if (!first)
            p = put_str(p, ", ");
        p = put_dec(p, n);
        first = 0;
    }
    return p;
}

static unsigned count8(uint32_t bits, unsigned lane)
{
    unsigned n, k = 0;

    for (n = 0; n < 8; n++)
        k += bits >> (8 * lane + n) & 1;
    return k;
}

/* The evidence of one bank (design 6). */
static void bank_evidence(const struct bank *b, unsigned which)
{
    char line[64], *p;
    const char *bank = bank_name[which];
    uint32_t zero = b->zero, one = b->one, pair = 0;
    unsigned lane, k, shown = 0, total = 0;

    if (b->has_pair) {
        p = put_str(line, sockets[which][b->pair_lo / 8]);
        p = put_str(p, " data bit ");
        p = put_dec(p, b->pair_lo % 8);
        p = put_str(p, " and ");
        p = put_str(p, sockets[which][b->pair_hi / 8]);
        p = put_str(p, " data bit ");
        p = put_dec(p, b->pair_hi % 8);
        put_str(p, " move together");
        evidence(line);
        pair = (1u << b->pair_lo) | (1u << b->pair_hi);
    }
    for (lane = 0; lane < 4; lane++) {
        uint32_t z = zero & ~one & ~pair, o = one & ~zero & ~pair, n = zero & one & ~pair;
        unsigned nz = count8(z, lane), no = count8(o, lane), nn = count8(n, lane);
        unsigned all = count8(zero | one, lane), kinds = (nz > 0) + (no > 0) + (nn > 0);

        if (all == 8) {
            p = put_str(line, sockets[which][lane]);
            put_str(p, ": missing or dead");
            evidence(line);
            continue;
        }
        if (kinds == 0)
            continue;
        p = put_str(line, sockets[which][lane]);
        p = put_str(p, nz + no + nn == 1 ? ": data bit " : ": data bits ");
        if (kinds > 1) {
            p = put_list(p, z | o | n, lane);
            p = put_str(p, " fail");
        } else if (nz) {
            p = put_list(p, z, lane);
            p = put_str(p, nz == 1 ? " reads 0 whatever is written" : " read 0");
        } else if (no) {
            p = put_list(p, o, lane);
            p = put_str(p, no == 1 ? " reads 1 whatever is written" : " read 1");
        } else {
            p = put_list(p, n, lane);
            p = put_str(p, nn == 1 ? " does not follow writes" : " do not follow writes");
        }
        if (p - line > COLUMNS - COL_EVIDENCE) {    /* the count of bits instead (M7) */
            p = put_str(line, sockets[which][lane]);
            p = put_str(p, ": ");
            p = put_dec(p, nz + no + nn);
            put_str(p, kinds > 1 ? " data bits fail" : nz ? " data bits read 0"
                       : no ? " data bits read 1" : " data bits do not follow writes");
        }
        evidence(line);
    }
    for (k = 2; k < 32; k++)
        total += b->lines_bad >> k & 1;
    for (k = 2; k < 32; k++) {
        if (!(b->lines_bad >> k & 1))
            continue;
        if (total > LINES_SHOWN + 1 && shown == LINES_SHOWN)
            break;
        p = put_str(line, bank);
        p = put_str(p, "address line ");
        p = put_dec(p, k);
        put_str(p, " has no effect");
        evidence(line);
        shown++;
    }
    if (total > LINES_SHOWN + 1) {
        p = put_str(line, bank);
        p = put_str(p, "and ");
        p = put_dec(p, total - LINES_SHOWN);
        put_str(p, " more address lines fail");
        evidence(line);
    }
}

/* Main RAM's line; cells_fault: the cell test found a fault (M6), which
   turns the line to a cross. Its own lines are cells.c's. */
int ram_report(const struct ram_result *r, int cells_fault)
{
    char found[48], *p;
    int fail;

    if (r->needs) {
        p = put_str(found, "not tested: needs ");
        if (r->needs & 1)
            p = put_str(p, "VIA1");
        if (r->needs == 3)
            p = put_str(p, " and ");
        if (r->needs & 2)
            put_str(p, "VIA2");
        report_line("Main RAM", found, V_SKIP);
        return 0;
    }
    if (!r->a.present) {
        report_line("Main RAM", "SIMM3+4: none", V_FAIL);
        evidence("SIMM3+4: no SIMM answers");
        evidence("not tested: SIMM1+2");
        return 1;
    }
    p = put_bank(found, bank_name[0], &r->a);
    p = put_str(p, "   ");
    put_bank(p, bank_name[1], &r->b);
    fail = bank_fault(&r->a) || bank_fault(&r->b) || cells_fault;
    report_line("Main RAM", found, fail ? V_FAIL : V_OK);
    bank_evidence(&r->a, 0);
    if (r->b.present)
        bank_evidence(&r->b, 1);
    return fail;
}
