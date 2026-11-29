/* probe.c: the investigation ROM (make probe), second round. It runs the
   diagnostic ROM's own pass, tests and long RAM test included, and shows raw
   values where the board and MAME still disagree after the first round
   (docs/probe/PROBE.md): ADB, traced at the start of each pass and again
   just before the ROM's ADB test; the sound chip's interrupt to VIA2 while
   it plays; and the SWIM's line, fixed after the first round. Nothing
   reaches a disk. */
#include "diag.h"

#define FIRST       6                   /* rows 6 to 36: the probe's; 37-38 the RAM zone */
#define TICKS_MS    783u                /* VIA1 timer 2 counts per ms (783.36 kHz) */

static struct result r1, r2, rs, rz;
static struct ram_result rr;
static struct sound_result snd;
static struct swim_result sw;
static struct rtc_result rt;
static struct adb_result ad;
static struct fpu_result fp;
static struct vrom_result vr;
static struct vcheck_result vc;
static struct capture cap;
static int row, drives_once, protected_once;
static uint8_t first_drives;

static char *put_hex(char *p, uint32_t v, unsigned digits)
{
    while (digits--)
        *p++ = "0123456789ABCDEF"[v >> (4 * digits) & 0xF];
    *p = 0;
    return p;
}

/* A whole row from column col: s, then spaces to the last column. */
static void show_at(unsigned col, const char *s)
{
    char line[COLUMNS + 1];
    unsigned i;

    for (i = 0; i < col; i++)
        line[i] = ' ';
    for (; i < COLUMNS && *s; i++)
        line[i] = *s++;
    for (; i < COLUMNS; i++)
        line[i] = ' ';
    line[COLUMNS] = 0;
    if (row <= ROW_LAST)
        text_at(row++, 0, line);
}

static void show(const char *s)
{
    show_at(0, s);
}

/* A test's report, captured: its line as the ROM draws it, then at most
   `lines` of its evidence. */
static void show_capture(unsigned lines)
{
    char line[COLUMNS + 1];
    unsigned i;

    for (i = 0; i < COLUMNS; i++)
        line[i] = ' ';
    line[COLUMNS] = 0;
    for (i = 0; cap.name[i]; i++)
        line[i] = cap.name[i];
    for (i = 0; cap.found[i] && COL_FOUND + i < COLUMNS - 2; i++)
        line[COL_FOUND + i] = cap.found[i];
    line[COLUMNS - 1] = cap.verdict ? cap.verdict : ' ';
    show(line);
    for (i = 0; i < cap.nlines && i < lines; i++)
        show_at(2, cap.line[i]);
}

static uint32_t t2(void)
{
    return via_counter(&via1_chip, 8, 9);
}

/* ---- VIA and RAM: what the first round showed, kept in view ---- */

static void via_line(void)
{
    char s[64], *p;

    p = put_str(s, "VIA1 t1 ");
    p = put_dec(p, r1.t1);
    p = put_str(p, " t2 ");
    p = put_dec(p, r1.t2);
    p = put_str(p, "  VIA2 t1 ");
    p = put_dec(p, r2.t1);
    p = put_str(p, " t2 ");
    p = put_dec(p, r2.t2);
    p = put_str(p, "  MAME ");
    put_dec(p, via_ticks);
    show(s);
}

static void bank_line(const char *name, const struct bank *b)
{
    char s[64], *p;

    p = put_str(s, name);
    if (!b->present) {
        put_str(p, "none");
    } else {
        p = put_dec(p, b->size >> 20);
        p = put_str(p, "MB at ");
        p = put_dec(p, b->base >> 20);
        p = put_str(p, "MB 0:");
        p = put_hex(p, b->zero, 8);
        p = put_str(p, " 1:");
        p = put_hex(p, b->one, 8);
        p = put_str(p, " L:");
        put_hex(p, b->lines_bad, 8);
    }
    show(s);
}

/* ---- ADB: each exchange, step by step (adb.c's, traced) ---- */

#define ORB         0
#define DDRB        2
#define SR          10
#define ACR         11
#define IFR         13
#define PB3         0x08
#define BYTE_WAIT   7834u
#define AFTER_CMD   40u
#define AFTER_IDLE  157u

static volatile uint8_t *v1(unsigned n)
{
    return chip_reg(&via1_chip, n);
}

static void set_state(uint8_t st)
{
    *v1(ORB) = (uint8_t)((*v1(ORB) & ~0x30) | st << 4);
}

/* As adb.c's wait, also giving the counts gone. */
static int wait(uint32_t counts, int flag, uint32_t *gone)
{
    uint32_t prev = t2(), now;
    unsigned i;

    *gone = 0;
    for (i = 0; i < 20000u; i++) {
        if (flag && (*v1(IFR) & 0x04))
            return 1;
        now = t2();
        *gone += (prev - now) & 0xFFFF;
        prev = now;
        if (*gone >= counts)
            break;
    }
    return 0;
}

static void idle(void)
{
    uint32_t g;

    *v1(ACR) &= (uint8_t)~0x10;
    (void)*v1(SR);
    set_state(3);
    (void)wait(AFTER_IDLE, 0, &g);
}

static char *put_wait(char *p, int ok, uint32_t g)
{
    return ok ? put_dec(p, g) : put_str(p, "none");
}

/* One Talk as adb.c's talk_once, every step on one row:
   "2F 312 H 62+640 01+655 FF-650 ok": the command's wait in counts, H if PB3
   was on after it (a reply held), then each byte, + PB3 off, - PB3 on. */
static void talk_row(uint8_t cmd)
{
    static const char *const end[] = { "ok", "dead", "no device", "short", "endless" };
    char s[64], *p;
    uint32_t g;
    uint8_t st, x;
    unsigned i, outcome = 0;
    int ok;

    p = put_hex(s, cmd, 2);
    p = put_str(p, " ");
    *v1(ACR) |= 0x10;
    *v1(SR) = cmd;
    set_state(0);
    ok = wait(BYTE_WAIT, 1, &g);
    p = put_wait(p, ok, g);
    if (!ok) {
        idle();
        outcome = 1;
        goto done;
    }
    p = put_str(p, *v1(ORB) & PB3 ? "  " : " H");
    (void)wait(AFTER_CMD, 0, &g);
    *v1(ACR) &= (uint8_t)~0x10;
    (void)*v1(SR);
    set_state(1);
    for (i = 0; i < 3; i++) {
        ok = wait(BYTE_WAIT, 1, &g);
        p = put_str(p, " ");
        if (!ok) {
            p = put_str(p, "none");
            outcome = 3;
            break;
        }
        st = *v1(ORB);
        x = *v1(SR);
        p = put_hex(p, x, 2);
        p = put_str(p, st & PB3 ? "+" : "-");
        p = put_dec(p, g);
        if (!(st & PB3) && i == 0) {
            outcome = 2;
            break;
        }
        if (!(st & PB3) && i == 2)
            break;
        if (i == 2) {
            outcome = 4;
            break;
        }
        *v1(ORB) ^= 0x30;
    }
    idle();
done:
    p = put_str(p, " ");
    put_str(p, end[outcome]);
    show(s);
}

/* The interrupt line as found, then six exchanges: the keyboard and the
   mouse asked who they are, then for their data, then who they are again. */
static void adb_trace(const char *when)
{
    static const uint8_t cmds[] = { 0x2F, 0x3F, 0x2C, 0x3C, 0x2F, 0x3F };
    char s[64], *p;
    uint8_t acr0, ddrb0;
    unsigned i;
    int before;

    if (!via1_usable(&r1)) {
        p = put_str(s, "ADB ");
        p = put_str(p, when);
        put_str(p, ": VIA1 cannot be used");
        show(s);
        return;
    }
    before = !(*v1(ORB) & PB3);
    acr0 = *v1(ACR);
    ddrb0 = *v1(DDRB);
    *v1(8) = 0xFF;
    *v1(9) = 0xFF;
    *v1(ORB) |= 0x30;
    *v1(DDRB) = (uint8_t)((ddrb0 | 0x30) & ~PB3);
    *v1(ACR) = (uint8_t)((acr0 & ~0x1C) | 0x0C);
    (void)*v1(SR);
    p = put_str(s, "ADB ");
    p = put_str(p, when);
    p = put_str(p, ": PB3 ");
    p = put_str(p, before ? "on" : "off");
    p = put_str(p, ", set up ");
    p = put_str(p, *v1(ORB) & PB3 ? "off" : "on");
    p = put_str(p, ", ACR ");
    p = put_hex(p, acr0, 2);
    p = put_str(p, " DDRB ");
    put_hex(p, ddrb0, 2);
    show(s);
    for (i = 0; i < sizeof cmds; i++)
        talk_row(cmds[i]);
    set_state(3);
    *v1(ACR) = acr0;
    *v1(DDRB) = ddrb0;
}

/* ---- Sound: its interrupt to VIA2 (CB1, IFR bit 4) while it plays ---- */

#define ASC         0x50F14000
#define R_MODE      0x801
#define R_CONTROL   0x802
#define R_STATUS    0x804
#define R_VOLUME    0x806
#define R_RATE      0x807

static uint8_t rd(unsigned off)
{
    int v = probe_read8((volatile uint8_t *)(ASC + off));

    return v < 0 ? 0xEE : (uint8_t)v;
}

static void wr(unsigned off, uint8_t v)
{
    (void)probe_write8((volatile uint8_t *)(ASC + off), v);
}

static unsigned fill(unsigned i, unsigned n, unsigned period, int stereo)
{
    while (n--) {
        uint8_t v = i % period < period / 2 ? 0xC0 : 0x40;

        wr(0, v);
        if (stereo)
            wr(0x400, v);
        i++;
    }
    return i;
}

/* The FIFO filled as the ROM does, 300 ms watched: each CB1 flag counted,
   the status read and the flag cleared, 512 samples more (at most 8 times).
   From the first flag to the second, 512 samples: the sample rate. */
static void cb1_variant(const char *name, int stereo, unsigned period)
{
    volatile uint8_t *ifr2 = chip_reg(&via2_chip, 13);
    char s[64], *p;
    uint32_t prev, now, gone = 0, at1 = 0, at2 = 0, polls;
    uint8_t pre, st = 0;
    unsigned i, events = 0;

    wr(R_MODE, 0);
    wr(R_VOLUME, 0x60);
    wr(R_RATE, 0);
    wr(R_CONTROL, stereo ? 0x02 : 0x00);
    (void)rd(R_STATUS);
    *ifr2 = 0x10;
    pre = *ifr2 & 0x10 ? 1 : 0;
    wr(R_MODE, 1);
    i = fill(0, 0x3FE, period, stereo);
    prev = t2();
    for (polls = 0; polls < 400000u && gone < 300 * TICKS_MS; polls++) {
        (void)rd(0x800);                  /* brings MAME's chip up to date (asc.cpp:309) */
        now = t2();
        gone += (prev - now) & 0xFFFF;
        prev = now;
        if (!(*ifr2 & 0x10))
            continue;
        events++;
        if (events == 1)
            at1 = gone;
        if (events == 2)
            at2 = gone;
        st |= rd(R_STATUS);
        *ifr2 = 0x10;
        if (events <= 8)
            i = fill(i, 0x200, period, stereo);
    }
    wr(R_MODE, 0);
    wr(R_VOLUME, 0);
    wr(R_CONTROL, 0);
    *ifr2 = 0x10;

    p = put_str(s, name);
    p = put_str(p, " pre ");
    p = put_dec(p, pre);
    p = put_str(p, " n ");
    p = put_dec(p, events);
    p = put_str(p, " @");
    p = put_dec(p, at1);
    if (events >= 2) {
        p = put_str(p, " +");
        p = put_dec(p, at2 - at1);
        p = put_str(p, " ");
        p = put_dec(p, 512u * 783360u / (at2 - at1));
        p = put_str(p, "Hz");
    }
    p = put_str(p, " st ");
    put_hex(p, st, 2);
    show(s);
}

static void sound_probe(void)
{
    char s[64], *p;

    if (!via2_usable(&r2) || !via1_usable(&r1)) {
        show("Sound: not probed, needs VIA1 and VIA2");
        return;
    }
    p = put_str(s, "VIA2 PCR ");
    p = put_hex(p, *chip_reg(&via2_chip, 12), 2);
    p = put_str(p, " IER ");
    put_hex(p, *chip_reg(&via2_chip, 14), 2);
    show(s);
    cb1_variant("CB1 mono  ", 0, 40);
    cb1_variant("CB1 stereo", 1, 24);
}

static void no_redraw(void)
{
}

void probe_main(void)
{
    text_at(ROW_TITLE, 0, "SE/30 DIAG PROBE 2");
    text_at(ROW_SUMMARY, 0, "Counts: VIA1 timer 2, 1.28 us each. Photograph it all.");
    zone_frame();
    cells_zone();
    for (pass_number = 1;; pass_number++) {
        title_pass(pass_number);
        if (pass_number > 1)
            cells_zone();
        row = FIRST;

        adb_trace("pass start");          /* after the last pass's long RAM test */

        if (pass_number > 1)              /* the diagnostic ROM's pass, as main.c */
            vcheck(&vc);
        scc_reset();
        walk(&via1_chip, &r1);
        walk(&via2_chip, &r2);
        via_timers(&via1_chip, &r1, &via2_chip, &r2);
        via1_chip.extra(&via1_chip, &r1);
        via2_chip.extra(&via2_chip, &r2);
        ram_test(&r1, &r2, &rr);
        scc_via1 = &r1;
        walk(&scc_chip, &rs);
        scc_chip.extra(&scc_chip, &rs);
        walk(&scsi_chip, &rz);
        scsi_chip.extra(&scsi_chip, &rz);
        sound_test(&r1, &r2, 0, &snd);
        swim_test(&r1, !drives_once, &sw);
        if (drives_once) {
            sw.drives = first_drives;
        } else if (sw.drives != 0xFF) {
            drives_once = 1;
            first_drives = sw.drives;
        }
        rtc_test(&r1, !protected_once, &rt);
        protected_once |= !rt.needs;

        adb_trace("before test");         /* where the diagnostic ROM tests ADB */
        adb_test(&r1, &ad);
        capture_begin(&cap);
        (void)adb_report(&ad);
        capture_end();
        show_capture(2);

        (void)fpu_test(&fp);
        vrom_test(&vr);

        via_line();
        bank_line("RAM A ", &rr.a);
        bank_line("RAM B ", &rr.b);
        capture_begin(&cap);
        (void)swim_report(&sw);
        capture_end();
        show_capture(2);
        sound_probe();
        while (row <= ROW_LAST)
            show("");

        cells_slice(&rr, no_redraw);
    }
}
