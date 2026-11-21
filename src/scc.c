/* scc.c: the serial chip (SCC, UG12): its table entry, its reset, the D/C
   check, and later its clock, interrupt and loopback. Nothing ever leaves the
   serial ports: RTS and DTR are never set.
   See docs/m4-scc-scsi/SCC_SCSI_DESIGN.md, sections 2 and 5.2. */
#include "diag.h"

/* Ports: +0 B control, +2 A control, +4 B data, +6 A data (z80scc.cpp:903-941,
   macii.cpp:900). A register is named channel * 16 + n, channel A = 1. */
#define SCC_BASE    0x50F04000
#define CH_A        16
#define WR(ch, n)   ((ch) + (n))

static volatile uint8_t *control(unsigned reg)
{
    return (volatile uint8_t *)(SCC_BASE + ((reg & CH_A) ? 2 : 0));
}

static volatile uint8_t *data_port(unsigned reg)
{
    return (volatile uint8_t *)(SCC_BASE + ((reg & CH_A) ? 6 : 4));
}

/* The Z8530 needs a few PCLK cycles between two accesses (design, unverified
   fact 6): about 4 us. */
static void recover(void)
{
    busy_loop(8);
}

/* WR0 points at register n for the next control access: n, or "point high"
   (0x08) plus n - 8. */
static int point(unsigned reg)
{
    unsigned n = reg & 15;
    int e;

    if (n == 0)
        return 0;
    e = probe_write8(control(reg), (uint8_t)(n < 8 ? n : 0x08 | (n - 8)));
    recover();
    return e;
}

static int scc_rd(const struct chip *c, unsigned reg)
{
    int v;

    (void)c;
    if (point(reg) < 0)
        return -1;
    v = probe_read8(control(reg));
    recover();
    return v;
}

static int scc_wr(const struct chip *c, unsigned reg, uint8_t v)
{
    int e;

    (void)c;
    if (point(reg) < 0)
        return -1;
    e = probe_write8(control(reg), v);
    recover();
    return e;
}

/* The chip has no reset line on the SE/30: the ROM resets it first. A control
   read sets the pointer back to 0 (it is undefined at power on), then WR9 =
   0xC0, the full reset: MIE off, the timer off, RTS and DTR off
   (z80scc.cpp:2031-2050). */
void scc_reset(void)
{
    (void)probe_read8(control(CH_A));
    recover();
    (void)scc_wr(0, WR(CH_A, 9), 0xC0);
}

/* D/C, the chip's data/control select: point channel A at register 12, read
   A's data port, then A's control port: it must read as RR12 A read plainly
   just before. Stuck at control, the data read took the pointer; stuck at
   data, the pointer never went in. */
static uint8_t dc_check(const struct chip *c)
{
    int plain = scc_rd(c, WR(CH_A, 12)), got;

    if (plain < 0 || point(WR(CH_A, 12)) < 0)
        return 0;
    (void)probe_read8(data_port(CH_A));
    recover();
    got = probe_read8(control(CH_A));
    recover();
    return (got < 0 || got != plain) ? 2 : 0;       /* line 1: D/C */
}

/* Its clock, interrupt and loopback, on channel B, clocked from RTxC
   (3.672 MHz on the board, Guide Fig 10-5; 3.6864 MHz in MAME). */
const struct result *scc_via1;

#define TC_CLOCK    7342        /* a timer tick every 7344 clocks: about 2 ms */
#define TICKS       20
#define POLLS       2000        /* reads of a status register: each about 10 us */
#define EXPECTED    36720       /* 3.672 MHz, in 100 Hz units */
enum { CLK_NONE, CLK_NEEDS_VIA1, CLK_NO_TICK, CLK_OFF };
enum { LOOP_NONE, LOOP_NOTHING, LOOP_WRONG };

static int via1_usable(void)
{
    return scc_via1 && !(scc_via1->flags & (NO_ANSWER | LINES_FAIL | DATA_FAIL | T2_STOPPED));
}

/* Wait for the timer's tick (RR3 A bit 0, channel B's external/status
   interrupt pending), then clear it (WR0 B = reset external/status). */
static int tick(const struct chip *c)
{
    unsigned i;

    for (i = 0; i < POLLS; i++) {
        if (scc_rd(c, WR(CH_A, 3)) & 0x01) {
            (void)scc_wr(c, WR(0, 0), 0x10);
            return 1;
        }
    }
    return 0;
}

static uint32_t via1_t2(void)
{
    return via_counter(&via1_chip, 8, 9);
}

/* The clock: 20 ticks of the timer, timed by VIA1's timer 2 (783.36 kHz),
   adding up the differences tick by tick so a slow clock cannot wrap it. */
static void clock_test(const struct chip *c, struct result *r)
{
    uint32_t total = 0, prev, now;
    unsigned k;
    int timed = via1_usable();

    if (timed) {
        *chip_reg(&via1_chip, 8) = 0xFF;
        *chip_reg(&via1_chip, 9) = 0xFF;
    }
    (void)scc_wr(c, WR(0, 12), TC_CLOCK & 0xFF);
    (void)scc_wr(c, WR(0, 13), TC_CLOCK >> 8);
    (void)scc_wr(c, WR(0, 14), 0x00);           /* the timer off, clocked from RTxC */
    (void)scc_wr(c, WR(0, 15), 0x02);           /* zero count: an external/status interrupt */
    (void)scc_wr(c, WR(0, 1), 0x01);            /* external/status interrupts on */
    (void)scc_wr(c, WR(CH_A, 9), 0x08);         /* MIE (the CPU stays masked) */
    (void)scc_wr(c, WR(0, 14), 0x01);           /* the timer runs */
    if (!tick(c)) {
        r->clock_why = CLK_NO_TICK;
        return;
    }
    if (!timed) {
        r->clock_why = CLK_NEEDS_VIA1;
        return;
    }
    prev = via1_t2();
    for (k = 0; k < TICKS; k++) {
        if (!tick(c)) {
            r->clock_why = CLK_NO_TICK;
            return;
        }
        now = via1_t2();
        total += (prev - now) & 0xFFFF;
        prev = now;
    }
    if (total == 0) {
        r->clock_why = CLK_NO_TICK;
        return;
    }
    r->clock100 = (uint32_t)(TC_CLOCK + 2) * TICKS * 7834u / total;
    if (r->clock100 < EXPECTED * 95 / 100 || r->clock100 > EXPECTED * 105 / 100)
        r->clock_why = CLK_OFF;
}

/* The interrupt: the timer still ticking, MIE on (WR9 = 0x0A: MIE, no
   vector), the CPU open to every level: one must come at level 4. */
static void interrupt_test(const struct chip *c, struct result *r)
{
    unsigned i, n;
    uint8_t mine = (uint8_t)(1 << c->level), seen;

    (void)scc_wr(c, WR(0, 0), 0x10);
    irq_levels = 0;
    irq_count = 0;
    (void)scc_wr(c, WR(CH_A, 9), 0x0A);
    set_ipl(0);
    for (i = 0; i < POLLS && !(irq_levels & mine); i++)
        (void)scc_rd(c, WR(0, 0));
    set_ipl(7);
    seen = irq_levels;
    (void)scc_wr(c, WR(0, 15), 0x00);
    (void)scc_wr(c, WR(0, 14), 0x00);
    (void)scc_wr(c, WR(0, 0), 0x10);
    (void)scc_wr(c, WR(CH_A, 9), 0x00);
    if (seen & mine)
        return;
    r->irq_why = IRQ_NEVER;
    for (n = 1; n < 8; n++) {
        if (seen >> n & 1) {
            r->irq_why = IRQ_LEVEL;
            r->irq_level = (uint8_t)n;
            break;
        }
    }
}

static int wait_status(const struct chip *c, uint8_t bit)
{
    unsigned i;

    for (i = 0; i < POLLS * 5; i++)
        if (scc_rd(c, WR(0, 0)) & bit)
            return 1;
    return 0;
}

/* The loopback: channel B sends to itself at about 9600 bit/s, the timer as
   its clock. RTS and DTR stay off: on the board, RTS off keeps the port's
   line driver off (Guide Fig 10-5), so nothing leaves the port. */
static void loopback_test(const struct chip *c, struct result *r)
{
    static const uint8_t bytes[4] = { 0x55, 0xAA, 0x00, 0xFF };
    unsigned i;
    int got;

    (void)scc_wr(c, WR(0, 4), 0x44);            /* x16 clock, 1 stop bit, no parity */
    (void)scc_wr(c, WR(0, 3), 0xC0);            /* 8 bits, receiver off */
    (void)scc_wr(c, WR(0, 5), 0x60);            /* 8 bits, transmitter off, RTS and DTR off */
    (void)scc_wr(c, WR(0, 11), 0x50);           /* both clocks from the timer; /TRxC an input */
    (void)scc_wr(c, WR(0, 12), 10);
    (void)scc_wr(c, WR(0, 13), 0);
    (void)scc_wr(c, WR(0, 14), 0x11);           /* local loopback, the timer on */
    (void)scc_wr(c, WR(0, 3), 0xC1);            /* receiver on */
    (void)scc_wr(c, WR(0, 5), 0x68);            /* transmitter on, RTS still off */
    for (i = 0; i < 4 && !r->loop_why; i++) {
        r->loop_sent = bytes[i];
        if (!wait_status(c, 0x04)) {            /* transmit buffer empty */
            r->loop_why = LOOP_NOTHING;
            break;
        }
        (void)probe_write8(data_port(0), bytes[i]);
        recover();
        if (!wait_status(c, 0x01)) {            /* a byte received */
            r->loop_why = LOOP_NOTHING;
            break;
        }
        got = probe_read8(data_port(0));
        recover();
        if (got != bytes[i]) {
            r->loop_got = (uint8_t)got;
            r->loop_why = LOOP_WRONG;
        }
    }
    (void)scc_wr(c, WR(0, 5), 0x60);
    (void)scc_wr(c, WR(0, 3), 0xC0);
    (void)scc_wr(c, WR(0, 14), 0x00);
}

static void scc_extra(const struct chip *c, struct result *r)
{
    if (r->flags)
        return;
    clock_test(c, r);
    if (r->clock_why == CLK_NO_TICK) {
        r->flags |= TIMERS_FAIL;
        (void)scc_wr(c, WR(0, 14), 0x00);
        (void)scc_wr(c, WR(CH_A, 9), 0x00);
        return;
    }
    if (r->clock_why == CLK_OFF)
        r->flags |= TIMERS_FAIL;
    interrupt_test(c, r);
    if (r->irq_why)
        r->flags |= IRQ_FAIL;
    loopback_test(c, r);
    if (r->loop_why)
        r->flags |= IRQ_FAIL;
}

/* "3.68": a clock in 100 Hz units, to 10 kHz. */
static char *put_mhz(char *p, uint32_t v100)
{
    uint32_t m = (v100 + 50) / 100;

    p = put_dec(p, m / 100);
    p = put_str(p, ".");
    if (m % 100 < 10)
        p = put_str(p, "0");
    return put_dec(p, m % 100);
}

static char *put_hex2(char *p, uint8_t v)
{
    static const char hex[] = "0123456789ABCDEF";

    *p++ = '$';
    *p++ = hex[v >> 4];
    *p++ = hex[v & 15];
    *p = 0;
    return p;
}

static void scc_found(const struct chip *c, const struct result *r, char *out)
{
    char *p;

    (void)c;
    if (r->clock100) {
        p = put_str(out, "registers, interrupt, clock ");
        p = put_mhz(p, r->clock100);
        put_str(p, " MHz");
    } else if (r->clock_why == CLK_NEEDS_VIA1 && !r->flags) {
        put_str(out, "registers, interrupt, loopback");
    } else {
        put_str(out, "registers, interrupt, clock, loopback");
    }
}

static void scc_more(const struct chip *c, const struct result *r)
{
    char line[64], *p;

    if (r->clock_why == CLK_NEEDS_VIA1)
        evidence("not tested: clock, needs VIA1");
    if (r->clock_why == CLK_NO_TICK) {
        evidence("clock: its timer never ticks");
        evidence("not tested: interrupt, loopback");
        return;
    }
    if (r->clock_why == CLK_OFF) {
        p = put_str(line, "clock ");
        p = put_mhz(p, r->clock100);
        put_str(p, " MHz, expected 3.67 MHz");
        evidence(line);
    }
    if (r->irq_why == IRQ_NEVER)
        evidence("interrupt never arrives");
    if (r->irq_why == IRQ_LEVEL) {
        p = put_str(line, "interrupt arrives at level ");
        p = put_dec(p, r->irq_level);
        p = put_str(p, ", expected ");
        put_dec(p, c->level);
        evidence(line);
    }
    if (r->loop_why == LOOP_NOTHING)
        evidence("loopback: nothing comes back");
    if (r->loop_why == LOOP_WRONG) {
        p = put_str(line, "loopback: sent ");
        p = put_hex2(p, r->loop_sent);
        p = put_str(p, ", came back ");
        put_hex2(p, r->loop_got);
        evidence(line);
    }
}

/* Every data bit is walked in WR12 of channel A (the timer's time constant,
   harmless with the timer off), the opposite to WR13 A. A/B: WR12 A and
   WR12 B must read apart (z80scc.cpp:1616-1628). */
const struct chip scc_chip __attribute__((aligned(4))) = {
    .extra = scc_extra, .name = "SCC", .position = "UG12",
    .rd = scc_rd, .wr = scc_wr, .found = scc_found, .more = scc_more, .line_check = dc_check,
    .base = SCC_BASE, .level = 4,
    .walk_reg = { WR(CH_A, 12), WR(CH_A, 12), WR(CH_A, 12), WR(CH_A, 12),
                  WR(CH_A, 12), WR(CH_A, 12), WR(CH_A, 12), WR(CH_A, 12) },
    .walk_mask = { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF },
    .far_reg = WR(CH_A, 13), .probe_bits = 0x28,
    .nset = 2, .nlines = 1, .nundo = 0,
    .set = { { WR(CH_A, 12), 0x28 }, { WR(0, 12), 0x88 } },
    .lines = { { 0, WR(CH_A, 12), WR(0, 12) } },
    .line_names = { "A/B", "D/C" },
    .untested = "clock, interrupt, loopback",
};
