/* vrom.c: the video ROM (UK6): its data and address pins, its identification
   block, and its checksum, as the Mac's own ROM checks a declaration ROM.
   It is read where it is, every byte through the probes.
   See docs/m5-rest/REST_DESIGN.md, sections 2, 5.7 and 6. */
#include "diag.h"

/* 8K, a byte per address (macii.cpp:916, 1172-1173). The block's last 20
   bytes (Designing Cards and Drivers, 3rd ed., pp.156-160). */
#define VROM_BASE   0xFEFFE000
#define SIZE        0x2000u
#define LENGTH_AT   0x1FF0
#define CRC_AT      0x1FF4
#define LINES       13

enum { VR_BLOCK = 8, VR_CRC = 16 };

/* UK6's pins (a 2764), from the schematic's pin matrices. */
static const uint8_t data_pin[8] = { 11, 12, 13, 15, 16, 17, 18, 19 };
static const uint8_t addr_pin[LINES] = { 10, 9, 8, 7, 6, 5, 4, 3, 25, 24, 21, 23, 2 };
static const char *const data_name[8] = { "D24", "D25", "D26", "D27", "D28", "D29", "D30", "D31" };

static int bus_error;

static uint8_t rd(unsigned off)
{
    int v = probe_read8((volatile uint8_t *)(VROM_BASE + off));

    if (v < 0) {
        bus_error = 1;
        return 0;
    }
    return (uint8_t)v;
}

static uint32_t rd32(unsigned off)
{
    return (uint32_t)rd(off) << 24 | (uint32_t)rd(off + 1) << 16 |
           (uint32_t)rd(off + 2) << 8 | rd(off + 3);
}

/* The block's known bytes: Format 1, the test pattern, Reserved 0,
   ByteLanes $0F (every lane: the ROM answers at every address). */
static int block_found(void)
{
    return rd(0x1FF9) == 0x01 && rd32(0x1FFA) == 0x5A932BC7 &&
           rd(0x1FFE) == 0x00 && rd(0x1FFF) == 0x0F;
}

/* Over Length bytes ending at the top: rotate left 1, add the byte; the CRC
   field counts as 0. Checked on Fred's se30vrom.uk6 (2026-11-21). */
static uint32_t checksum(void)
{
    uint32_t length = rd32(LENGTH_AT), s = 0, i;

    if (length == 0 || length > SIZE)
        length = SIZE;
    for (i = SIZE - length; i < SIZE; i++) {
        s = s << 1 | s >> 31;
        if (i < CRC_AT || i >= CRC_AT + 4)
            s += rd(i);
    }
    return s;
}

void vrom_test(struct vrom_result *r)
{
    uint8_t ones = 0, zeros = 0, first;
    unsigned i, k;

    memset(r, 0, sizeof *r);
    bus_error = 0;
    first = rd(0);
    /* Over the whole 8K: a pin that never reads 1, or never 0. An address
       pin fault still reads real bytes, so it cannot show here. */
    for (i = 0; i < SIZE && !bus_error; i++) {
        uint8_t b = rd(i);

        ones |= b;
        zeros |= (uint8_t)~b;
    }
    if (bus_error || (ones == first && zeros == (uint8_t)~first)) {
        r->flags = NO_ANSWER;             /* a bus error, or every byte the same */
        return;
    }
    r->zero = (uint8_t)~ones;
    r->one = (uint8_t)~zeros;
    if (r->zero | r->one) {
        r->flags = DATA_FAIL;
        return;
    }
    /* A pin with no effect: byte i and byte i ^ (1 << k) read alike for every
       i < 256 (Fred's file differs at least 184 times for each k). */
    for (k = 0; k < LINES; k++) {
        int same = 1;

        for (i = 0; i < 256 && same; i++)
            if (rd(i) != rd(i ^ (1u << k)))
                same = 0;
        if (same)
            r->lines_bad |= (uint16_t)(1 << k);
    }
    if (r->lines_bad) {
        r->flags = LINES_FAIL;
        return;
    }
    if (!block_found()) {
        r->flags = VR_BLOCK;
        return;
    }
    r->crc = checksum();
    r->stored = rd32(CRC_AT);
    if (r->crc != r->stored)
        r->flags = VR_CRC;
    if (bus_error)
        r->flags = NO_ANSWER;
}

static char *put_hex8(char *p, uint32_t v)
{
    static const char hex[] = "0123456789ABCDEF";
    int i;

    for (i = 28; i >= 0; i -= 4)
        *p++ = hex[v >> i & 15];
    *p = 0;
    return p;
}

int vrom_report(const struct vrom_result *r)
{
    char found[48], line[64], name[4], *p;
    unsigned n;

    if (r->flags & NO_ANSWER) {
        report_line("Video ROM UK6", "no answer", V_FAIL);
        return 1;
    }
    p = put_str(found, "checksum");
    if (r->crc) {
        p = put_str(p, " ");
        put_hex8(p, r->crc);
    }
    report_line("Video ROM UK6", found, r->flags ? V_FAIL : V_OK);
    for (n = 0; n < 8; n++) {
        if (r->zero >> n & 1)
            pin_evidence("UK6", data_pin[n], data_name[n], ": always reads 0");
        if (r->one >> n & 1)
            pin_evidence("UK6", data_pin[n], data_name[n], ": always reads 1");
    }
    if (r->flags & DATA_FAIL)
        evidence("not tested: address lines, checksum");
    for (n = 0; n < LINES; n++) {
        if (!(r->lines_bad >> n & 1))
            continue;
        p = put_str(name, "A");
        put_dec(p, n);
        pin_evidence("UK6", addr_pin[n], name, " has no effect");
    }
    if (r->flags & LINES_FAIL)
        evidence("not tested: checksum");
    if (r->flags & VR_BLOCK)
        evidence("no identification block at its end: UK6 is damaged");
    if (r->flags & VR_CRC) {
        p = put_str(line, "checksum ");
        p = put_hex8(p, r->crc);
        p = put_str(p, ", stored ");
        p = put_hex8(p, r->stored);
        put_str(p, ": UK6 is damaged");
        evidence(line);
    }
    return r->flags != 0;
}
