/* patterns.c: the interrupt button's screen patterns (M7). Each press shows
   the next of five patterns, four for the monitor and one for the video
   shift register; the sixth goes back to the report, and the tests carry
   on where they were. nmi (crt.S) only counts the presses: they are served at the poll points of main.c and
   cells.c, between two tests, never inside one.
   See docs/m7-real/REAL_DESIGN.md, sections 5.8 and 5.9. */
#include "diag.h"

#define PIC_ADDR    0xFE008040  /* the picture in page 2 (hw.inc PIC) */
#define LINE_BYTES  64
#define LINES       342
#define WIDTH       512
#define DEBOUNCE    585000u     /* busy_loop turns: about 300 ms (via.c: 20000 = 10.24 ms) */

static void (*redraw_fn)(void);

void patterns_redraw(void (*redraw)(void))
{
    redraw_fn = redraw;
}

/* A line of the picture from its buffer: drawing never reads video RAM. */
static void put_line(unsigned y, const uint8_t *buf)
{
    volatile uint8_t *p = (volatile uint8_t *)(PIC_ADDR + y * LINE_BYTES);
    unsigned i;

    for (i = 0; i < LINE_BYTES; i++)
        p[i] = buf[i];
}

static void dot(uint8_t *buf, int x)
{
    if (x >= 0 && x < WIDTH)
        buf[x >> 3] |= (uint8_t)(0x80 >> (x & 7));
}

/* Pattern 1 (Fred, 2026-11-29): the screen's edge pixels white, a black
   frame one pixel in (x 1 and 510, y 1 and 340), and squares of GRID pixels
   from the frame, mirrored about the centre. Every square is 28 by 28: the
   pixels left in the middle make the centre bars, x 253-258 (6 pixels) and
   y 169-172 (4 pixels). */
#define GRID        28

/* p on a grid line of a side of n pixels whose centre bar is lo..hi. */
static int on_grid(int p, int n, int lo, int hi)
{
    int q = p < lo ? p - 1 : n - 2 - p;  /* from the near frame line */

    if (p >= lo && p <= hi)
        return 1;
    return q >= 0 && q % GRID == 0;
}

static void grid_line(unsigned y, uint8_t *buf)
{
    int x;

    if (y == 0 || y == LINES - 1)
        return;
    if (on_grid((int)y, LINES, 169, 172)) {
        memset(buf, 0xFF, LINE_BYTES);
        buf[0] = 0x7F;
        buf[LINE_BYTES - 1] = 0xFE;
        return;
    }
    for (x = 1; x < WIDTH - 1; x++)
        if (on_grid(x, WIDTH, 253, 258))
            dot(buf, x);
}

/* Pattern 2: rings (the pixels within half a pixel of the radius) and a
   cross at the centre. */
static const struct { int16_t x, y, r; } rings[] = {
    { 256, 171, 160 }, { 256, 171, 80 },
    { 48, 48, 40 }, { 463, 48, 40 }, { 48, 293, 40 }, { 463, 293, 40 },
};

static void ring_line(unsigned y, uint8_t *buf)
{
    unsigned k;
    int dx;

    for (k = 0; k < sizeof rings / sizeof rings[0]; k++) {
        int32_t dy = (int32_t)y - rings[k].y, r = rings[k].r;
        int32_t outer = (2 * r + 1) * (2 * r + 1) - 4 * dy * dy;
        int32_t inner = (2 * r - 1) * (2 * r - 1) - 4 * dy * dy;

        if (outer <= 0)
            continue;
        for (dx = 0; dx <= r + 1; dx++) {
            int32_t d = 4 * dx * dx;

            if (d < outer && d >= inner) {
                dot(buf, rings[k].x + dx);
                dot(buf, rings[k].x - dx);
            }
        }
    }
    if (y == 171)
        for (dx = 240; dx <= 272; dx++)
            dot(buf, dx);
    if (y >= 155 && y <= 187)
        dot(buf, 256);
}

/* Pattern 5 (Fred, 2026-11-29): the video shift register, the 74LS166 at UE8
   (Fred's photo, 2026-11-29), one on the board, which shifts each byte of video RAM out as 8 pixels. Its
   input H goes out first, at the load, then G ... A (TI SN74LS166A
   datasheet, rev. March 1988, p. 2-529: A to H toward QH, pin 13; DIP pins
   A 2, B 3, C 4, D 5, E 10, F 11, G 12, H 14): pixel x mod 8 = k is pin
   pins[k]. A staircase of 8 steps of 19 lines, 1-pixel lines 8 pixels
   apart, the step k on pixel k: black on white above (a pin stuck white
   empties its step), white on black below (a pin stuck black fills it).
   The captions between the halves.
   A stuck pin also cuts every letter on the screen at its pixel: the label
   of step k is placed so that pixel k falls on the glyphs' blank column
   (column 7 of every character of the labels, tools/font.py), so the label
   naming a stuck pin is always whole (Fred, 2026-11-29). */
#define STEP        19
#define HALF        (8 * STEP)          /* lines 0-151: the top half */
#define BOTTOM      (LINES - HALF)      /* lines 190-341: the bottom half */
#define MARGIN      12                  /* bytes: the labels' 96 pixels */

static const char *const pins[8] = {
    "pin 14 (H)", "pin 12 (G)", "pin 11 (F)", "pin 10 (E)",
    "pin 5 (D)", "pin 4 (C)", "pin 3 (B)", "pin 2 (A)",
};

static const char *const caption[5] = {
    "Pattern 1 of 5: grid, for size and centring",
    "Pattern 2 of 5: circles, for shape",
    "Pattern 3 of 5: fine dots, for focus",
    "Pattern 4 of 5: white, for brightness",
    "Pattern 5 of 5: UE8 (LS166), a missing step = that pin stuck",
};
static const char next_s[] = "Press the interrupt button for the next pattern";
static const char back_s[] = "Press the interrupt button to go back to the tests";

static unsigned len(const char *s)
{
    unsigned n = 0;

    while (s[n])
        n++;
    return n;
}

/* ORs line r of the glyphs of s into a line buffer, from pixel x. */
static void text_line(uint8_t *buf, unsigned x, unsigned r, const char *s)
{
    unsigned i;

    for (i = 0; s[i]; i++, x += 8) {
        unsigned b = font[10 * (uint8_t)s[i] + r];

        buf[x >> 3] |= (uint8_t)(b >> (x & 7));
        if (x & 7)
            buf[(x >> 3) + 1] |= (uint8_t)(b << (8 - (x & 7)));
    }
}

static void centred_line(uint8_t *buf, unsigned r, const char *s)
{
    text_line(buf, 8 * ((64 - len(s)) / 2), r, s);
}

static void shift_line(unsigned y, uint8_t *buf)
{
    uint8_t inv;
    unsigned k, i, r;

    if (y >= HALF && y < BOTTOM) {      /* the captions, on white */
        r = y - HALF;
        if (r >= 7 && r < 17)
            centred_line(buf, r - 7, caption[4]);
        if (r >= 21 && r < 31)
            centred_line(buf, r - 21, back_s);
        return;
    }
    inv = y >= BOTTOM ? 0xFF : 0;
    r = y - (inv ? BOTTOM : 0);
    k = r / STEP;
    for (i = MARGIN; i < LINE_BYTES; i++)
        buf[i] = (uint8_t)(0x80 >> k);
    r = r % STEP;
    if (r >= 5 && r < 15)               /* column 7 of each glyph on pixel k */
        text_line(buf, 8 + ((k + 1) & 7), r - 5, pins[k]);
    if (inv)
        for (i = 0; i < LINE_BYTES; i++)
            buf[i] = (uint8_t)~buf[i];
}

/* A caption centred on the screen's 64 columns; text_at's column 0 is the
   screen's column 2. */
static void centred(int row, const char *s)
{
    text_at(row, (int)(64 - len(s)) / 2 - 2, s);
}

static void draw(unsigned k)
{
    uint8_t buf[LINE_BYTES];
    unsigned y;

    for (y = 0; y < LINES; y++) {
        memset(buf, 0, LINE_BYTES);
        if (k == 1)
            grid_line(y, buf);
        else if (k == 2)
            ring_line(y, buf);
        else if (k == 3)
            memset(buf, y & 1 ? 0x55 : 0xAA, LINE_BYTES);
        else if (k == 5)
            shift_line(y, buf);
        put_line(y, buf);
    }
    if (k < 5) {
        centred(14, caption[k - 1]);   /* lines 141-160 */
        centred(15, next_s);
    }
}

/* A press waiting: the five patterns, a press each, then the report back.
   The wait for a press is the user's and has no bound: power off ends it as
   a press does (design 5.8). 1 when the patterns were shown. */
int patterns_poll(void)
{
    unsigned k;

    if (!presses)
        return 0;
    for (k = 1; k <= 5; k++) {
        draw(k);
        busy_loop(DEBOUNCE);            /* a switch that bounces: one press */
        presses = 0;
        while (!presses)
            ;
    }
    busy_loop(DEBOUNCE);
    presses = 0;
    if (redraw_fn)
        redraw_fn();
    return 1;
}
