/* cells.c: the cell test, the long RAM test of SPEC.md rule 5. After each
   pass, a slice: four parts of 1 MB, alternating the two banks, each part a
   march (March C-) on two backgrounds. Its RAM zone at the bottom of the
   screen, and its evidence lines under Main RAM.
   See docs/m6-passes/PASSES_DESIGN.md, sections 5.5, 6.3 and 6.4. */
#include "diag.h"

#define MB              0x100000u
#define LONGS           (MB / 4)
#define SLICE           4               /* parts after each pass */
#define SWEEPS          12              /* per part: 6 per background */
#define BAR             10
#define BAR_MIN         3

static const char *const who[2] = { "SIMM3A 3B 4A 4B", "SIMM1A 1B 2A 2B" };
static const char *const sockets[2][4] = {
    { "SIMM3A", "SIMM3B", "SIMM4A", "SIMM4B" },     /* D0-7 ... D24-31 */
    { "SIMM1A", "SIMM1B", "SIMM2A", "SIMM2B" },
};
static const char *const bank_name[2] = { "SIMM3+4", "SIMM1+2" };

static uint32_t wrong[2][4];            /* wrong reads, per bank and SIMM (M7) */
static uint32_t bad[2];                 /* the CPU data bits seen wrong, per bank */
static uint8_t  no_answer[2];           /* a bus error in a part of that bank */
static uint32_t ram_pass;               /* the RAM pass; 0 before the first */
static uint32_t mb[2];                  /* this RAM pass's banks, in MB: the parts' order */
static uint32_t done;                   /* parts done in this RAM pass */
static uint32_t sweeps;                 /* sweeps done in this RAM pass */
static int      skipped;                /* a slice found nothing to test, before any RAM pass */

/* One part, as probe_call hands it over. */
struct part {
    volatile uint32_t *lo;
    uint32_t good;
    unsigned bank;
};

static uint32_t total(void)
{
    return mb[0] + mb[1];
}

/* A bank's MB when this pass's Main RAM can be cell-tested there, else 0:
   present, its address lines passed. Every data bit is tested, also those
   the quick test found bad (M7: docs/m7-real/REAL_DESIGN.md 5.7). */
static uint32_t bank_mb(const struct ram_result *r, const struct bank *b)
{
    if (r->needs || !b->present || b->lines_bad)
        return 0;
    return b->size / MB;
}

/* Part p of the RAM pass: its bank and its MB in that bank (design 5.5). */
static void part_of(uint32_t p, unsigned *bank, uint32_t *n)
{
    uint32_t m = mb[0] < mb[1] ? mb[0] : mb[1];

    if (p < 2 * m) {
        *bank = p % 2;
        *n = p / 2;
    } else {
        *bank = mb[0] > mb[1] ? 0 : 1;
        *n = m + (p - 2 * m);
    }
}

static unsigned length(const char *s)
{
    unsigned n = 0;

    while (s[n])
        n++;
    return n;
}

/* "RAM cells, pass 1: SIMM1A 1B 2A 2B" and "5.3 of 16 MB  ███░░░░░░░". */
static void zone(const char *what)
{
    char left[COLUMNS + 1], right[COLUMNS + 1], *p;
    uint32_t all = total() * SWEEPS, tenths = sweeps * 10 / SWEEPS, full;
    unsigned cells = BAR, i;

    p = put_str(left, "RAM cells, pass ");
    p = put_dec(p, ram_pass);
    p = put_str(p, ": ");
    put_str(p, what);
    p = put_dec(right, tenths / 10);
    p = put_str(p, ".");
    p = put_dec(p, tenths % 10);
    p = put_str(p, " of ");
    p = put_dec(p, total());
    p = put_str(p, " MB  ");
    while (cells > BAR_MIN && length(left) + 2 + length(right) + cells > COLUMNS)
        cells--;
    full = all ? sweeps * cells / all : 0;
    for (i = 0; i < cells; i++)
        *p++ = i < full ? V_FULL[0] : V_EMPTY[0];
    *p = 0;
    zone_text(left, right);
}

/* A wrong read: its bits noted, and one more wrong read for each SIMM (a
   byte of d) it touched, saturating. About 30 instructions: a bad bit costs
   the march little (M7, design 5.7). Out of line, so that the sweeps' loops
   keep their values in registers. */
static void __attribute__((noinline)) note(unsigned bank, uint32_t d)
{
    unsigned lane;

    bad[bank] |= d;
    for (lane = 0; lane < 4; lane++)
        if ((d >> (8 * lane) & 0xFF) && wrong[bank][lane] != 0xFFFFFFFFu)
            wrong[bank][lane]++;
}

/* One sweep: read and compare with e (check), then write w (write), up or
   down. Always inlined with constant flags: each sweep is its own loop. */
static inline __attribute__((always_inline))
void sweep(const struct part *t, int up, int check, uint32_t e, int write, uint32_t w)
{
    volatile uint32_t *a = up ? t->lo : t->lo + LONGS - 1;
    volatile uint32_t *const end = up ? t->lo + LONGS : t->lo - 1;
    const uint32_t good = t->good;      /* in registers: the RAM writes cannot change them */
    const unsigned bank = t->bank;
    uint32_t d;

    for (; a != end; up ? a++ : a--) {
        if (check) {
            d = (*a ^ e) & good;
            if (d)
                note(bank, d);
        }
        if (write)
            *a = w;
    }
    sweeps++;
    zone(who[t->bank]);
    if (patterns_poll())                /* the interrupt button (M7) */
        icache(1);                      /* busy_loop left it off */
}

/* March C- on the backgrounds 0 and alternating bits (design 5.5). */
static void march(void *arg)
{
    const struct part *t = arg;
    static const uint32_t background[2] = { 0x00000000u, 0x55555555u };
    unsigned k;

    for (k = 0; k < 2; k++) {
        uint32_t p = background[k], q = ~p;

        sweep(t, 1, 0, 0, 1, p);
        sweep(t, 1, 1, p, 1, q);
        sweep(t, 1, 1, q, 1, p);
        sweep(t, 0, 1, p, 1, q);
        sweep(t, 0, 1, q, 1, p);
        sweep(t, 0, 1, p, 0, 0);
    }
}

/* Every count and bus error summed: it moves when anything was found. */
static uint32_t found(void)
{
    uint32_t s = no_answer[0] + no_answer[1];
    unsigned b, n;

    for (b = 0; b < 2; b++)
        for (n = 0; n < 4; n++)
            s += wrong[b][n];
    return s;
}

/* The zone between two slices. */
void cells_zone(void)
{
    if (ram_pass == 0)
        zone_text(skipped ? "RAM cells: not tested: needs Main RAM"
                          : "RAM cells: start after the first pass", "");
    else
        zone("paused");
}

/* A slice, after a pass, with that pass's Main RAM result (rule 1). A part
   whose bank this pass cannot test waits for a later slice. */
void cells_slice(const struct ram_result *now, void (*redraw)(void))
{
    const struct bank *banks[2] = { &now->a, &now->b };
    struct part t;
    uint32_t n, before;
    unsigned i, bank;

    if (ram_pass == 0 || done == total()) {           /* a new RAM pass */
        uint32_t a = bank_mb(now, &now->a), b = bank_mb(now, &now->b);

        if (!a && !b) {
            skipped = ram_pass == 0;
            cells_zone();
            return;
        }
        ram_pass++;
        mb[0] = a;
        mb[1] = b;
        done = sweeps = 0;
    }
    for (i = 0; i < SLICE && done < total(); i++) {
        part_of(done, &bank, &n);
        if (n >= bank_mb(now, banks[bank]))
            break;
        t.lo = (volatile uint32_t *)(banks[bank]->base + n * MB);
        t.good = 0xFFFFFFFFu;
        t.bank = bank;
        zone(who[bank]);
        before = found();
        icache(1);
        if (probe_call(march, &t) < 0)
            no_answer[bank] = 1;
        icache(0);
        done++;
        sweeps = done * SWEEPS;
        if (found() != before)
            redraw();
    }
    cells_zone();
}

int cells_fault(void)
{
    return found() != 0;
}

static char *put_times(char *p, uint32_t n)
{
    if (n > 9999999u)
        return put_str(p, "9999999+");
    return put_dec(p, n);
}

/* Under Main RAM: a line per bank that stopped answering, then one per SIMM
   with a wrong read (design 6.3). */
void cells_report(void)
{
    char line[96], *p;                  /* the list form may pass 60: then it is replaced */
    unsigned b, lane, n, first;

    for (b = 0; b < 2; b++) {
        if (no_answer[b]) {
            p = put_str(line, bank_name[b]);
            put_str(p, ": no answer during the cell test");
            evidence(line);
        }
        for (lane = 0; lane < 4; lane++) {
            uint32_t sum = wrong[b][lane];
            unsigned bits = 0;

            if (!sum)
                continue;
            for (n = 0; n < 8; n++)
                bits += bad[b] >> (8 * lane + n) & 1;
            p = put_str(line, sockets[b][lane]);
            p = put_str(p, bits == 1 ? ": data bit " : ": data bits ");
            for (n = 0, first = 1; n < 8; n++) {
                if (!(bad[b] >> (8 * lane + n) & 1))
                    continue;
                if (!first)
                    p = put_str(p, ", ");
                p = put_dec(p, n);
                first = 0;
            }
            p = put_str(p, " wrong ");
            p = put_times(p, sum);
            put_str(p, " times in the cell test");
            if (length(line) > COLUMNS - COL_EVIDENCE) {    /* the count of bits instead */
                p = put_str(line, sockets[b][lane]);
                p = put_str(p, ": ");
                p = put_dec(p, bits);
                p = put_str(p, " bits wrong ");
                p = put_times(p, sum);
                put_str(p, " times in the cell test");
            }
            evidence(line);
        }
    }
}
