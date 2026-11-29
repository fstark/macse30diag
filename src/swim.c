/* swim.c: the floppy controller (SWIM, UJ11) and the drives on J8 and J6.
   Its register lines and five data bits in IWM mode, where nothing is
   written but the mode; then all eight data bits in its newer mode, through
   the register walk; then each drive's "installed" sense line.
   Nothing reaches a disk: register 7 (LSTRB high, the drive's command
   strobe) is never accessed, F (Q7 high) is written only with no drive
   enabled and never read, and a drive is enabled for microseconds.
   See docs/m5-rest/REST_DESIGN.md, sections 2, 5.3 and 6. */
#include "diag.h"

/* Register n at base + n * 0x200: its A0-A3 are the CPU's A9-A12
   (macii.cpp:393-412, 906). */
#define SWIM_BASE   0x50F16000
#define SETTLE      40          /* busy_loop turns: about 20 us, for a sense line */

enum { SWIM_NO_MODE = 1 };

static int bus_error;
static const struct swim_result *shown;    /* for found and more */

static volatile uint8_t *reg(unsigned n)
{
    return (volatile uint8_t *)(SWIM_BASE + n * 0x200);
}

/* IWM mode: each access to register n flips a switch (swim1.cpp:147-172). */
static uint8_t iwm(unsigned n)
{
    int v = probe_read8(reg(n));

    if (v < 0) {
        bus_error = 1;
        return 0xFF;
    }
    return (uint8_t)v;
}

static void iwm_w(unsigned n, uint8_t v)
{
    if (probe_write8(reg(n), v) < 0)
        bus_error = 1;
}

/* The newer mode: writes at 0-7, reads at 8-15 (Linux swim.c:40-61; MAME
   reads offset & 7, swim1.cpp:184). */
static int ism_r(const struct chip *c, unsigned n)
{
    (void)c;
    return probe_read8(reg(8 + n));
}

static int ism_w(const struct chip *c, unsigned n, uint8_t v)
{
    (void)c;
    return probe_write8(reg(n), v);
}

/* On the board, the access that turns Q6 on (D) reads $FF, the next one (E)
   the status: a register is selected by one access, read by the next (Fred's
   SE/30, the investigation ROM, 2026-11-29: D FF, E 80, C FF on every lane).
   MAME switches first and reads the new register at once (swim1.cpp:147-172):
   selecting, then reading at E, gives the status on both. */
static uint8_t status(void)
{
    (void)iwm(0xD);
    return iwm(0xE);
}

/* A read in IWM mode is the status (bits 0-5 mostly 0, the mode being 0) or
   $FF-like (the data latch, idle): a majority over bits 0-5, so one stuck
   data bit cannot flip it. */
static int ff_like(uint8_t v)
{
    unsigned i, ones = 0;

    for (i = 0; i < 6; i++)
        ones += v >> i & 1;
    return ones >= 3;
}

/* The register lines, nothing written, no drive enabled (the prototype's
   order: each line is the first that can reach the registers it tests).
   0: passed; else bit 4: no answer, bits 0-3: the line. */
static uint8_t lines(void)
{
    if (ff_like(status())) {               /* L0: Q6 on, Q7 off: the status */
        (void)iwm(0x8);                    /* the enable off: A2 stuck low turned D into 9 */
        return 0x10;
    }
    if (!ff_like(iwm(0xC)))                /* L1, A0: Q6 off: the data latch */
        return 0x01;
    (void)iwm(0xD);
    if (ff_like(iwm(0xE)) || !ff_like(iwm(0xC)))     /* L2, A1 */
        return 0x02;
    (void)iwm(0xD);
    if (ff_like(iwm(0x8)) || !ff_like(iwm(0xC)))     /* L3, A2 */
        return 0x04;
    (void)iwm(0xD);
    if (ff_like(iwm(0x4)) || !ff_like(iwm(0xC)))     /* L4, A3 */
        return 0x08;
    return 0;
}

/* Data bits 0-4 through the IWM mode register: written at F with Q6 on and
   no drive enabled, read in the status at E (swim1.cpp:583-589, 646-659). */
static void mode_bits(struct result *r)
{
    static const uint8_t v[10] = { 0x01, 0x02, 0x04, 0x08, 0x10, 0x1E, 0x1D, 0x1B, 0x17, 0x0F };
    unsigned i;

    (void)iwm(0xD);
    for (i = 0; i < 10; i++) {
        uint8_t got;

        iwm_w(0xF, v[i]);
        (void)iwm(0xE);                    /* Q7 off: selects the status */
        got = iwm(0xE) & 0x1F;
        r->zero |= (uint8_t)(v[i] & ~got);
        r->one |= (uint8_t)(~v[i] & got & 0x1F);
    }
    iwm_w(0xF, 0x00);
    (void)iwm(0xE);
    (void)iwm(0xC);
    /* A bit that read wrong both ways does not follow writes. */
}

/* Into the newer mode: four writes to F with nothing between (swim1.cpp:554-
   581); its mode register then reads with bit 6 set. */
static int enter_ism(void)
{
    int m;

    (void)iwm(0xE);
    (void)iwm(0x8);
    (void)iwm(0xD);
    iwm_w(0xF, 0x57);
    iwm_w(0xF, 0x17);
    iwm_w(0xF, 0x57);
    iwm_w(0xF, 0x57);
    m = ism_r(0, 6);
    return m >= 0 && (m & 0x40);
}

/* Back to IWM mode, its mode at 0, the switches off (swim1.cpp:316-327). */
static void leave_ism(void)
{
    (void)ism_w(0, 5, 0x00);
    (void)ism_w(0, 6, 0xF8);
    (void)iwm(0xE);
    (void)iwm(0xC);
    (void)iwm(0xD);
    iwm_w(0xF, 0x00);
    (void)iwm(0xE);
    (void)iwm(0xC);
}

/* Is a drive there: SEL (VIA1 PA5) low and CA0-CA2 high select its
   "installed" sense, which reads 0 in status bit 7 when it is there
   (IM III pp.III-34 to 36). Mode bit 2: the enable drops at once. */
static uint8_t drives(void)
{
    volatile uint8_t *ddra = chip_reg(&via1_chip, 3), *ora = chip_reg(&via1_chip, 15);
    uint8_t ddra0 = *ddra, ora0 = *ora, found = 0;
    unsigned d;

    *ora = ora0 & ~0x20;                   /* register 15: no handshake, CA2's flag stays */
    *ddra = ddra0 | 0x20;
    (void)iwm(0xD);
    iwm_w(0xF, 0x04);
    (void)iwm(0xE);
    for (d = 0; d < 2; d++) {
        (void)iwm(0x6);                    /* LSTRB low, first */
        (void)iwm(0x1);
        (void)iwm(0x3);
        (void)iwm(0x5);                    /* CA0-CA2 high: "installed" */
        (void)iwm(0xA + d);                /* J8: drive 1, J6: drive 2 */
        (void)iwm(0x9);                    /* enabled */
        busy_loop(SETTLE);
        if (!(iwm(0xE) & 0x80))
            found |= (uint8_t)(1 << d);
        (void)iwm(0x8);                    /* disabled */
    }
    (void)iwm(0x0);
    (void)iwm(0x2);
    (void)iwm(0x4);
    (void)iwm(0x6);
    (void)iwm(0xA);
    (void)iwm(0xD);
    iwm_w(0xF, 0x00);
    (void)iwm(0xE);
    (void)iwm(0xC);
    *ddra = ddra0;
    *ora = ora0;
    return found;
}

void swim_test(const struct result *via1, int ask_drives, struct swim_result *r)
{
    uint8_t bad;

    memset(r, 0, sizeof *r);
    r->drives = 0xFF;
    shown = r;
    bus_error = 0;
    bad = lines();
    if (bus_error || bad == 0x10) {
        r->walk.flags = NO_ANSWER;
        return;
    }
    if (bad) {
        r->walk.lines_bad = bad;
        r->walk.flags = LINES_FAIL;
        return;
    }
    mode_bits(&r->walk);
    if (bus_error) {
        r->walk.flags = NO_ANSWER;
        return;
    }
    if (r->walk.zero | r->walk.one) {
        r->walk.flags = DATA_FAIL;
        return;
    }
    if (!enter_ism()) {
        r->why = SWIM_NO_MODE;
        r->walk.flags = IRQ_FAIL;
        (void)iwm(0xC);
        return;
    }
    walk(&swim_chip, &r->walk);
    leave_ism();
    if (r->walk.flags || bus_error) {
        if (bus_error)
            r->walk.flags = NO_ANSWER;
        return;
    }
    if (ask_drives && via1_usable(via1))  /* once: PASSES_DESIGN.md, 5.1 */
        r->drives = drives();
}

/* The SWIM's line from a result kept by main.c: its own evidence reads it. */
int swim_report(const struct swim_result *r)
{
    shown = r;
    return chip_report(&swim_chip, &r->walk);
}

static void swim_found(const struct chip *c, const struct result *r, char *out)
{
    static const char *const text[4] = {
        "registers, no drive on J8 or J6", "registers, drive on J8, none on J6",
        "registers, drive on J6, none on J8", "registers, drives on J8 and J6",
    };

    (void)c;
    if (r->flags)
        put_str(out, "registers, drives");
    else if (shown->drives == 0xFF)
        put_str(out, "registers");
    else
        put_str(out, text[shown->drives & 3]);
}

static void swim_more(const struct chip *c, const struct result *r)
{
    (void)c;
    if (shown->why == SWIM_NO_MODE) {
        evidence("UJ11 does not switch to its newer mode: the chip itself");
        evidence("not tested: drives");
    } else if (!r->flags && shown->drives == 0xFF) {
        evidence("not tested: drives, needs VIA1");
    }
}

/* The walk in the newer mode: every data bit in the setup register (write 5,
   read 13), the opposite to the parameter RAM (write 3). The register lines
   were checked in IWM mode: no set or lines here. */
const struct chip swim_chip __attribute__((aligned(4))) = {
    .name = "SWIM", .position = "UJ11",
    .rd = ism_r, .wr = ism_w, .found = swim_found, .more = swim_more,
    .base = SWIM_BASE, .stride = 0x200,
    .walk_reg = { 5, 5, 5, 5, 5, 5, 5, 5 },
    .walk_mask = { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF },
    .far_reg = 3, .probe_bits = 0x28,
    .line_names = { "A0 (UJ11 pin 37)", "A1 (UJ11 pin 40)", "A2 (UJ11 pin 41)", "A3 (UJ11 pin 42)" },
    .untested = "drives",
};
