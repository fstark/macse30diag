/* scsi.c: the SCSI chip (53C80, UI12): its table entry, and its bus lines,
   driven by the chip and read back. No device is ever selected: SEL only
   with the data bus released, the data bus only with SEL released, never
   arbitration, DMA or a command; RST once, the first time the bus test
   reaches it: later passes put what it found then in their result, so that
   a bad RST stays a steady fault (docs/m6-passes/PASSES_DESIGN.md, 5.1).
   See docs/m4-scc-scsi/SCC_SCSI_DESIGN.md, sections 2, 5.3 and 6. */
#include "diag.h"

int scsi_reset_done;            /* the bus reset was pulsed, once */
static uint32_t rst_off;        /* RST stayed off when driven, that time */
static uint8_t rst_n, rst_a[6], rst_b[6];   /* the pairs it moved with */

/* Register n at base + n * 0x10, a byte at an even address (macii.cpp:308-312,
   363-369); 0x50F1xxxx mirrors 0x5001xxxx. Never touched: registers 5-7 for
   writing, the pseudo-DMA addresses. */
#define SCSI_BASE   0x50F10000
#define ODR         0           /* write: output data; read: the bus data (CSD) */
#define ICR         1           /* initiator command: asserts data, ATN, SEL, BSY, ACK, RST */
#define MR          2           /* mode: arbitration, DMA, target mode... */
#define TCR         3           /* target command: I/O, C/D, MSG, REQ in target mode */
#define CSBS        4           /* read: bus status; write: select enable */
#define BSR         5           /* read: bus and status (ATN, ACK) */
#define RPI         7           /* read: clears the chip's interrupt and errors */

static volatile uint8_t *reg_at(unsigned n)
{
    return (volatile uint8_t *)(SCSI_BASE + n * 0x10);
}

static int scsi_rd(const struct chip *c, unsigned reg)
{
    (void)c;
    return probe_read8(reg_at(reg));
}

static int scsi_wr(const struct chip *c, unsigned reg, uint8_t v)
{
    (void)c;
    return probe_write8(reg_at(reg), v);
}

static uint8_t R(unsigned reg)
{
    int v = probe_read8(reg_at(reg));

    return v < 0 ? 0 : (uint8_t)v;
}

static void W(unsigned reg, uint8_t v)
{
    (void)probe_write8(reg_at(reg), v);
}

/* The bus lines, as bits: DB0-DB7, then the control lines. Their names and
   their pins on the external DB-25 (J4, schematic; Guide p.378). */
enum { DB0 = 0, ATN = 8, SEL, BSY, ACK, RST, IO, CD, MSG, REQ, NLINES };
static const char *const line_name[NLINES] = {
    "DB0", "DB1", "DB2", "DB3", "DB4", "DB5", "DB6", "DB7",
    "ATN", "SEL", "BSY", "ACK", "RST", "I/O", "C/D", "MSG", "REQ",
};
static const uint8_t j4_pin[NLINES] = {
    8, 21, 22, 10, 23, 11, 12, 13, 17, 19, 6, 5, 4, 3, 15, 2, 1,
};

/* Every line read at once: CSD for the data, CSBS (without the parity bit)
   and BSR (ATN and ACK only: phase match is not a line). */
static uint32_t read_bus(void)
{
    uint32_t d = R(ODR);
    uint8_t s = R(CSBS) & 0xFE, b = R(BSR) & 0x03;

    return d
        | (uint32_t)(b >> 1 & 1) << ATN | (uint32_t)(s >> 1 & 1) << SEL
        | (uint32_t)(s >> 6 & 1) << BSY | (uint32_t)(b & 1) << ACK
        | (uint32_t)(s >> 7 & 1) << RST | (uint32_t)(s >> 2 & 1) << IO
        | (uint32_t)(s >> 3 & 1) << CD | (uint32_t)(s >> 4 & 1) << MSG
        | (uint32_t)(s >> 5 & 1) << REQ;
}

static void settle(void)
{
    busy_loop(20);              /* about 10 us: the bus settles */
}

static void add_pair(struct result *r, unsigned a, unsigned b)
{
    unsigned i, lo = a < b ? a : b, hi = a < b ? b : a;

    for (i = 0; i < r->npairs; i++)
        if (r->pair_a[i] == lo && r->pair_b[i] == hi)
            return;
    if (r->npairs < 6) {
        r->pair_a[r->npairs] = (uint8_t)lo;
        r->pair_b[r->npairs] = (uint8_t)hi;
    }
    r->npairs++;
}

/* One line driven: it must read on; on a terminated bus, no other may. */
static void check(struct result *r, unsigned line, uint32_t bus)
{
    unsigned k;

    if (!(bus >> line & 1))
        r->bus_off |= 1u << line;
    if (r->bus_driven_only)
        return;
    for (k = 0; k < NLINES; k++)
        if (k != line && (bus >> k & 1))
            add_pair(r, line, k);
}

static void scsi_extra(const struct chip *c, struct result *r)
{
    static const uint8_t icr_line[4][2] = {
        { 0x02, ATN }, { 0x04, SEL }, { 0x08, BSY }, { 0x10, ACK },
    };
    static const uint8_t tcr_line[4][2] = {
        { 0x01, IO }, { 0x02, CD }, { 0x04, MSG }, { 0x08, REQ },
    };
    unsigned i, n;

    (void)c;
    if (r->flags)
        return;
    W(ICR, 0);
    W(MR, 0);
    W(TCR, 0);
    W(CSBS, 0);                                 /* select enable: none */
    for (i = 0; i < 8; i++)
        r->bus_idle_on |= read_bus();
    r->bus_driven_only = r->bus_idle_on != 0;

    if (!scsi_reset_done) {                     /* the bus reset: once, the first time */
        unsigned n0 = r->npairs;

        W(ICR, 0x80);                           /* RST: held 50 us */
        busy_loop(100);
        check(r, RST, read_bus());
        W(ICR, 0);
        settle();
        (void)R(RPI);                           /* RST raised the chip's interrupt */
        rst_off = r->bus_off & (1u << RST);
        for (rst_n = 0; n0 + rst_n < r->npairs && n0 + rst_n < 6; rst_n++) {
            rst_a[rst_n] = r->pair_a[n0 + rst_n];
            rst_b[rst_n] = r->pair_b[n0 + rst_n];
        }
        scsi_reset_done = 1;
    } else {                                    /* what it found then, again */
        r->bus_off |= rst_off;
        for (i = 0; i < rst_n; i++)
            add_pair(r, rst_a[i], rst_b[i]);
    }

    for (n = 0; n < 8; n++) {                   /* DB0-DB7, SEL released */
        W(ODR, (uint8_t)(1 << n));
        W(ICR, 0x01);
        settle();
        check(r, DB0 + n, read_bus());
        W(ICR, 0);
        settle();
    }
    W(ODR, 0);
    for (i = 0; i < 4; i++) {                   /* ATN, SEL, BSY, ACK, the data bus released */
        if (icr_line[i][1] == SEL && (r->bus_idle_on & 0xFF))
            continue;                           /* a data line on + SEL would select */
        W(ICR, icr_line[i][0]);
        settle();
        check(r, icr_line[i][1], read_bus());
        W(ICR, 0);
        settle();
    }
    W(MR, 0x40);                                /* target mode, TCR and ICR at 0 */
    for (i = 0; i < 4; i++) {                   /* I/O, C/D, MSG, REQ */
        W(TCR, tcr_line[i][0]);
        settle();
        check(r, tcr_line[i][1], read_bus());
        W(TCR, 0);
        settle();
    }
    W(MR, 0);
    (void)R(RPI);
    if (r->bus_off || r->npairs)
        r->flags |= IRQ_FAIL;                   /* a bus line fault */
}

static void scsi_found(const struct chip *c, const struct result *r, char *out)
{
    (void)c;
    put_str(out, r->bus_driven_only && !(r->flags & (LINES_FAIL | DATA_FAIL))
                 ? "registers, bus lines driven" : "registers, bus lines");
}

static char *put_names(char *p, uint32_t lines)
{
    unsigned k, shown = 0, total = 0;

    for (k = 0; k < NLINES; k++)
        total += lines >> k & 1;
    for (k = 0; k < NLINES; k++) {
        if (!(lines >> k & 1))
            continue;
        if (total > 3 && shown == 2) {
            p = put_str(p, " and ");
            p = put_dec(p, total - 2);
            return put_str(p, " more");
        }
        if (shown)
            p = put_str(p, ", ");
        p = put_str(p, line_name[k]);
        shown++;
    }
    return p;
}

static void scsi_more(const struct chip *c, const struct result *r)
{
    char line[64], *p;
    unsigned k, shown = 0, total, i;

    (void)c;
    total = r->npairs;
    for (k = 0; k < NLINES; k++)
        total += r->bus_off >> k & 1;
    for (k = 0; k < NLINES && shown < 6; k++) {
        if (!(r->bus_off >> k & 1))
            continue;
        p = put_str(line, "bus line ");
        p = put_str(p, line_name[k]);
        p = put_str(p, " (J4 pin ");
        p = put_dec(p, j4_pin[k]);
        put_str(p, "): stays off when driven");
        evidence(line);
        shown++;
    }
    for (i = 0; i < r->npairs && i < 6 && shown < 6; i++) {
        p = put_str(line, "bus lines ");
        p = put_str(p, line_name[r->pair_a[i]]);
        p = put_str(p, " and ");
        p = put_str(p, line_name[r->pair_b[i]]);
        p = put_str(p, " move together (J4 pins ");
        p = put_dec(p, j4_pin[r->pair_a[i]]);
        p = put_str(p, ", ");
        p = put_dec(p, j4_pin[r->pair_b[i]]);
        put_str(p, ")");
        evidence(line);
        shown++;
    }
    if (total > shown) {
        p = put_str(line, "and ");
        p = put_dec(p, total - shown);
        put_str(p, " more bus lines fail");
        evidence(line);
    }
    if (r->bus_driven_only) {
        unsigned one = (r->bus_idle_on & (r->bus_idle_on - 1)) == 0;

        p = put_str(line, one ? "bus line on, nothing driving it: "
                              : "bus lines on, nothing driving them: ");
        put_names(p, r->bus_idle_on);
        evidence(line);
        evidence(one ? "plug in a drive or a terminator: if it stays on, it is"
                     : "plug in a drive or a terminator: if they stay on, they");
        evidence(one ? "stuck on; then the shorts are tested too"
                     : "are stuck on; then the shorts are tested too");
    }
}

/* Data bits 0-1 are walked in TCR (initiator mode: it drives nothing), 2-7 in
   MR, never with arbitration or DMA; TCR goes back to 0 before MR is walked,
   so target mode (bit 6) is only on with TCR and ICR at 0. The opposite goes
   to ODR, not driven with ICR at 0. Register lines A0-A2: MR and TCR, ICR
   and TCR, MR and register 6 (never written; design, unverified fact 2). */
const struct chip scsi_chip __attribute__((aligned(4))) = {
    .extra = scsi_extra, .name = "SCSI", .position = "UI12",
    .rd = scsi_rd, .wr = scsi_wr, .found = scsi_found, .more = scsi_more,
    .base = SCSI_BASE, .stride = 0x10,
    .walk_reg = { TCR, TCR, MR, MR, MR, MR, MR, MR },
    .walk_mask = { 0x0F, 0x0F, 0xFC, 0xFC, 0xFC, 0xFC, 0xFC, 0xFC },
    .far_reg = ODR, .probe_bits = 0x84,
    .nset = 2, .nlines = 3, .nundo = 2,
    .set = { { MR, 0x84 }, { TCR, 0x05 } },
    .lines = { { 0, MR, TCR }, { 1, ICR, TCR }, { 2, MR, 6 } },
    .undo = { { TCR, 0 }, { MR, 0 } },
    .line_names = { "A0", "A1", "A2" },
    .untested = "bus lines",
};
