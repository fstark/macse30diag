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

static void scc_found(const struct chip *c, const struct result *r, char *out)
{
    (void)c;
    (void)r;
    put_str(out, "registers");
}

static void scc_extra(const struct chip *c, struct result *r)
{
    (void)c;
    (void)r;
}

/* Every data bit is walked in WR12 of channel A (the timer's time constant,
   harmless with the timer off), the opposite to WR13 A. A/B: WR12 A and
   WR12 B must read apart (z80scc.cpp:1616-1628). */
const struct chip scc_chip __attribute__((aligned(4))) = {
    .extra = scc_extra, .name = "SCC", .position = "UG12",
    .rd = scc_rd, .wr = scc_wr, .found = scc_found, .line_check = dc_check,
    .base = SCC_BASE, .level = 4,
    .walk_reg = { WR(CH_A, 12), WR(CH_A, 12), WR(CH_A, 12), WR(CH_A, 12),
                  WR(CH_A, 12), WR(CH_A, 12), WR(CH_A, 12), WR(CH_A, 12) },
    .walk_mask = { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF },
    .far_reg = WR(CH_A, 13), .probe_bits = 0x28,
    .nset = 2, .nlines = 1, .nundo = 0,
    .set = { { WR(CH_A, 12), 0x28 }, { WR(0, 12), 0x88 } },
    .lines = { { 0, WR(CH_A, 12), WR(0, 12) } },
    .line_names = { "A/B", "D/C" },
    .untested = "",
};
