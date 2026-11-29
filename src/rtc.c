/* rtc.c: the clock chip (UK4): its 1 Hz to VIA1 CA2, its seconds, which must
   advance, and the date it holds. It is only read, then write-protected:
   the one write, the "final write" Inside Macintosh III asks for after a
   read (p.III-38). See docs/m5-rest/REST_DESIGN.md, sections 2, 5.4 and 6. */
#include "diag.h"

/* VIA1 port B: PB0 data, PB1 clock, PB2 enable (0 = on) (macii.cpp:433,
   449-451). Bits 3-7 are never changed (ADB, the VBL enable). */
#define DATA        0x01
#define CLK         0x02
#define ENB         0x04

#define PERIOD      39168u      /* 50 ms of VIA1 timer 2 (783.36 kHz) */
#define PERIODS     24          /* 1.2 s at most */
#define CAP         100000u     /* reads of the timer per period, at most */
#define LOST_YEAR   1989        /* before it, the date was reset or never set (M7) */

static volatile uint8_t *orb, *ddrb;
static uint8_t base, ddr0;

/* MAME shifts a bit on the falling edge, the real chip (IM III's order:
   clock low, data, clock high) on the rising one: three writes per bit work
   for both (macrtc.cpp:191-238). */
static void begin(void)
{
    ddr0 = *ddrb;
    base = *orb & 0xF8;
    *orb = base | ENB | CLK;
    *ddrb = ddr0 | 0x07;
    *orb = base | CLK;
}

static void send(uint8_t v)
{
    int i;

    for (i = 7; i >= 0; i--) {
        uint8_t b = (uint8_t)(v >> i & 1);

        *orb = base | CLK | b;
        *orb = base | b;
        *orb = base | CLK | b;
    }
}

static uint8_t receive(void)
{
    uint8_t x = 0;
    int i;

    *ddrb = (uint8_t)((ddr0 | 0x06) & ~DATA);
    for (i = 0; i < 8; i++) {           /* exactly 8: a 9th underflows MAME's count (macrtc.cpp:223) */
        *orb = base;
        *orb = base | CLK;
        x = (uint8_t)(x << 1 | (*orb & DATA));
    }
    return x;
}

static void end(void)
{
    *orb = base | ENB | CLK;
    *ddrb = ddr0;
}

static uint8_t read_reg(uint8_t cmd)
{
    uint8_t v;

    begin();
    send(cmd);
    v = receive();
    end();
    return v;
}

/* The seconds, low byte first: $81, $85, $89, $8D (IM III p.III-38). */
static uint32_t read4(void)
{
    return (uint32_t)read_reg(0x81) | (uint32_t)read_reg(0x85) << 8 |
           (uint32_t)read_reg(0x89) << 16 | (uint32_t)read_reg(0x8D) << 24;
}

/* Twice, and again until two reads agree (the count may tick between). */
static uint32_t seconds(int *odd)
{
    uint32_t a = read4(), b;
    int i;

    for (i = 0; i < 3; i++) {
        b = read4();
        if (a == b)
            break;
        a = b;
    }
    if (a != 0 && a != 0xFFFFFFFF)
        *odd = 1;
    return a;
}

static uint32_t t2(void)
{
    return via_counter(&via1_chip, 8, 9);
}

/* 50 ms on VIA1's timer 2, counted as differences mod 2^16 and capped in
   reads, so a timer that counts wrong cannot hold the test. */
static void wait_period(void)
{
    uint32_t prev = t2(), now, gone = 0;
    unsigned i;

    for (i = 0; i < CAP && gone < PERIOD; i++) {
        now = t2();
        gone += (prev - now) & 0xFFFF;
        prev = now;
    }
}

void rtc_test(const struct result *via1, int protect, struct rtc_result *r)
{
    volatile uint8_t *ifr = chip_reg(&via1_chip, 13);
    uint32_t s0, s;
    int odd = 0;
    unsigned k;

    memset(r, 0, sizeof *r);
    if (!via1_usable(via1)) {
        r->needs = 1;
        return;
    }
    orb = chip_reg(&via1_chip, 0);
    ddrb = chip_reg(&via1_chip, 2);
    *chip_reg(&via1_chip, 8) = 0xFF;
    *chip_reg(&via1_chip, 9) = 0xFF;
    s0 = s = seconds(&odd);
    *ifr = 0x01;                          /* CA2: falls every second (6522via.cpp:48-50) */
    for (k = 0; k < PERIODS && !(r->ticked && r->one_hz); k++) {
        wait_period();
        if (*ifr & 0x01)
            r->one_hz = 1;
        s = seconds(&odd);
        if (s - s0 == 1 || s - s0 == 2)
            r->ticked = 1;
    }
    r->seconds = s;
    r->odd = (uint8_t)odd;
    *ifr = 0x01;
    if (!protect)                         /* done in an earlier pass (PASSES_DESIGN.md, 5.1) */
        return;
    begin();                              /* the one write: write protection on ($35, $80) */
    send(0x35);
    send(0x80);
    end();
}

/* Seconds since 1904-01-01 (macseconds.cpp:41-55) as "2026-11-21 14:05". */
static char *put2(char *p, unsigned v)
{
    *p++ = (char)('0' + v / 10 % 10);
    *p++ = (char)('0' + v % 10);
    *p = 0;
    return p;
}

static unsigned year_of(uint32_t s, unsigned *month, unsigned *day)
{
    static const uint8_t mdays[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    uint32_t days = s / 86400u, q = days / 1461u, r = days % 1461u;
    unsigned year = 1904 + 4 * (unsigned)q, m = 0, n;

    if (r >= 366) {                       /* the first year of four is the leap one (2000 too) */
        r -= 366;
        year++;
        while (r >= 365) {
            r -= 365;
            year++;
        }
    }
    for (m = 0; m < 12; m++) {
        n = mdays[m] + (m == 1 && year % 4 == 0);
        if (r < n)
            break;
        r -= n;
    }
    *month = m + 1;
    *day = (unsigned)r + 1;
    return year;
}

static char *put_date(char *p, uint32_t s)
{
    unsigned month, day, year = year_of(s, &month, &day);
    uint32_t rest = s % 86400u;

    p = put_dec(p, year);
    p = put_str(p, "-");
    p = put2(p, month);
    p = put_str(p, "-");
    p = put2(p, day);
    p = put_str(p, " ");
    p = put2(p, (unsigned)(rest / 3600u));
    p = put_str(p, ":");
    return put2(p, (unsigned)(rest % 3600u / 60u));
}

int rtc_report(const struct rtc_result *r)
{
    char found[48], *p;
    unsigned month, day;
    int fault;

    if (r->needs) {
        report_line("Clock chip UK4", "not tested: needs VIA1", V_SKIP);
        return 0;
    }
    if (!r->ticked && !r->one_hz && !r->odd) {
        report_line("Clock chip UK4", "no answer", V_FAIL);
        return 1;
    }
    fault = !r->ticked || !r->one_hz;
    p = put_str(found, "1 Hz, seconds, ");
    put_date(p, r->seconds);
    report_line("Clock chip UK4", found, fault ? V_FAIL : V_OK);
    if (!r->ticked && !r->one_hz)
        evidence("the clock does not run: crystal Y1 or UK4");
    else if (!r->ticked)
        evidence("seconds do not advance: UK4 pins 5-7 to VIA1 UK12");
    else if (!r->one_hz)
        evidence("1 Hz never reaches VIA1: UK4 pin 1 to UK12 pin 43 (CA2)");
    if (year_of(r->seconds, &month, &day) < LOST_YEAR)
        evidence("date before 1989: set it; if lost again, battery BT1");
    return fault;
}
