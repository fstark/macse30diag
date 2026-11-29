/* adb.c: ADB (UL11, the controller, with VIA1): the controller answers,
   then it asks the keyboard (address 2) and the mouse (3) who they are
   (Talk register 3, the question the Mac asks at startup) and names what
   answered. Only Talk commands: nothing moves or resets a device.
   See docs/m5-rest/REST_DESIGN.md, sections 2, 5.5 and 6. */
#include "diag.h"

/* VIA1: ORB 0 (PB3 the controller's interrupt, 0 = on; PB4-5 the state),
   DDRB 2, SR 10, ACR 11, IFR 13 (Guide Fig 8-2 p.293; macii.cpp:428-451). */
#define ORB     0
#define DDRB    2
#define SR      10
#define ACR     11
#define IFR     13
#define PB3     0x08

enum { ST_COMMAND = 0, ST_EVEN = 1, ST_IDLE = 3 };
enum { T_OK, T_DEAD, T_NODEV, T_SHORT, T_ENDLESS, T_HELD };
enum { ADB_INT_ON = 1, ADB_ENDLESS = 2 };

#define BYTE_WAIT   7834u       /* 10 ms of VIA1 timer 2 (783.36 kHz) */
#define AFTER_CMD   40u         /* 50 us: the controller samples the command's last bit */
#define AFTER_IDLE  157u        /* 200 us: PB3 back to 1 */
#define CAP         20000u      /* reads of the timer per wait, at most */

static volatile uint8_t *v(unsigned n)
{
    return chip_reg(&via1_chip, n);
}

static void set_state(uint8_t st)
{
    *v(ORB) = (uint8_t)((*v(ORB) & ~0x30) | st << 4);     /* PB0-2, PB6: the clock chip, VBL */
}

static uint32_t t2(void)
{
    return via_counter(&via1_chip, 8, 9);
}

/* Up to `counts` of VIA1's timer 2 (differences mod 2^16, capped in reads),
   or until the shift register's flag (IFR bit 2) when `flag` is set. */
static int wait(uint32_t counts, int flag)
{
    uint32_t prev = t2(), now, gone = 0;
    unsigned i;

    for (i = 0; i < CAP; i++) {
        if (flag && (*v(IFR) & 0x04))
            return 1;
        now = t2();
        gone += (prev - now) & 0xFFFF;
        prev = now;
        if (gone >= counts)
            break;
    }
    return 0;
}

static void idle(void)
{
    *v(ACR) &= (uint8_t)~0x10;
    (void)*v(SR);
    set_state(ST_IDLE);
    (void)wait(AFTER_IDLE, 0);
}

/* One Talk, polled (Linux via-macii.c:327-560, made polled; measured in
   MAME, 2026-11-21): the command byte out on the controller's clock, then
   up to three flags in the even and odd states. PB3 on at the first byte:
   no device; at the third: the end of the reply. */
static int talk_once(uint8_t cmd, uint8_t reply[2], int *held)
{
    uint8_t s, x;
    unsigned i;

    *v(ACR) |= 0x10;                      /* shift out, on the controller's clock */
    *v(SR) = cmd;
    set_state(ST_COMMAND);
    if (!wait(BYTE_WAIT, 1)) {
        idle();
        return T_DEAD;
    }
    *held = !(*v(ORB) & PB3);             /* a reply held from the controller's own poll */
    (void)wait(AFTER_CMD, 0);
    *v(ACR) &= (uint8_t)~0x10;
    (void)*v(SR);
    set_state(ST_EVEN);
    for (i = 0; i < 3; i++) {
        if (!wait(BYTE_WAIT, 1)) {
            idle();
            return T_SHORT;
        }
        s = *v(ORB);
        x = *v(SR);
        if (!(s & PB3)) {
            if (i == 0) {
                idle();
                return T_NODEV;
            }
            if (i == 2) {
                idle();
                return T_OK;
            }
            /* i == 1: a service request from another device; the byte stands */
        }
        if (i == 2) {
            idle();
            return T_ENDLESS;
        }
        reply[i] = x;
        *v(ORB) ^= 0x30;                  /* even <-> odd */
    }
    idle();
    return T_OK;
}

static int talk(uint8_t cmd, uint8_t reply[2])
{
    int held = 0, t = T_DEAD;
    unsigned n;

    for (n = 0; n < 3; n++) {
        t = talk_once(cmd, reply, &held);
        if (!held || t == T_DEAD)
            return t;
    }
    return T_HELD;
}

/* A reply that is not one: reserved bits 7 and 4 of the first byte set, or a
   handler of $00 or $FF. The address nibble is not checked: a real device may
   answer with a random one (collision detection). */
static int garbled(const uint8_t reply[2])
{
    return (reply[0] & 0x90) || reply[1] == 0x00 || reply[1] == 0xFF;
}

void adb_test(const struct result *via1, struct adb_result *r)
{
    static const uint8_t cmd[2] = { 0x2F, 0x3F };     /* Talk register 3: keyboard, mouse */
    uint8_t acr0, ddrb0, empty[2];
    unsigned d;
    int t;

    memset(r, 0, sizeof *r);
    if (!via1_usable(via1)) {
        r->needs = 1;
        return;
    }
    acr0 = *v(ACR);
    ddrb0 = *v(DDRB);
    *chip_reg(&via1_chip, 8) = 0xFF;
    *chip_reg(&via1_chip, 9) = 0xFF;
    *v(ORB) |= 0x30;                      /* idle in the latch before the pins drive */
    *v(DDRB) = (uint8_t)((ddrb0 | 0x30) & ~PB3);
    *v(ACR) = (uint8_t)((acr0 & ~0x1C) | 0x0C);         /* shift in, on the controller's clock */
    (void)*v(SR);
    /* PB3 on: a reply the controller holds from its own polling, as after
       any Talk register 3 on the board (docs/probe/PROBE.md, round 2). It is
       collected and dropped by a Talk to address 5, where no device is, at
       most three times; still on, the line is stuck (M7: docs/m7-real/
       REAL_DESIGN.md 5.5). */
    for (d = 0; d < 3 && !(*v(ORB) & PB3); d++) {
        int held;

        (void)talk_once(0x5F, empty, &held);
    }
    if (!(*v(ORB) & PB3)) {
        r->answers = 1;
        r->why = ADB_INT_ON;
        goto out;
    }
    for (d = 0; d < 2; d++) {
        t = talk(cmd[d], r->reply[d]);
        if (t == T_DEAD) {
            if (d == 0)
                goto out;
            t = T_SHORT;
        }
        r->answers = 1;
        if (t == T_HELD) {
            r->why = ADB_INT_ON;
            goto out;
        }
        if (t == T_ENDLESS)
            r->why = ADB_ENDLESS;
        if (t == T_OK) {
            r->answered |= (uint8_t)(1 << d);
            if (garbled(r->reply[d]))
                r->garbled |= (uint8_t)(1 << d);
        }
        if (t == T_SHORT)
            r->garbled |= (uint8_t)(1 << d);
    }
    (void)talk(0x5F, empty);              /* address 5, empty: the controller then holds nothing */
out:
    set_state(ST_IDLE);
    *v(ACR) = acr0;
    *v(DDRB) = ddrb0;
}

int adb_report(const struct adb_result *r)
{
    static const char *const devices[4] = {
        "controller, no keyboard or mouse", "controller, keyboard, no mouse",
        "controller, no keyboard, mouse", "controller, keyboard, mouse",
    };
    int fault;

    if (r->needs) {
        report_line("ADB UL11", "not tested: needs VIA1", V_SKIP);
        return 0;
    }
    if (!r->answers) {
        report_line("ADB UL11", "no answer", V_FAIL);
        evidence("check UL11 and its lines to VIA1 UK12 (CB1, CB2)");
        return 1;
    }
    fault = r->why || r->garbled;
    report_line("ADB UL11", fault ? "controller" : devices[r->answered & 3], fault ? V_FAIL : V_OK);
    if (r->why == ADB_INT_ON) {
        evidence("interrupt to VIA1 PB3 stays on");
        evidence("not tested: keyboard, mouse");
        return 1;
    }
    if (r->why == ADB_ENDLESS)
        evidence("reply never ends: interrupt to VIA1 PB3 stays off");
    if (r->garbled & 1)
        evidence("keyboard's reply garbled: UL11 to VIA1 CB2");
    if (r->garbled & 2)
        evidence("mouse's reply garbled: UL11 to VIA1 CB2");
    return fault;
}
