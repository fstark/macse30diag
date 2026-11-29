/* patterns.c: the interrupt button's screen patterns (M7). Each press shows
   the next of four patterns for adjusting the monitor; the fifth goes back
   to the report, and the tests carry on where they were. nmi (crt.S) only
   counts the presses: they are served at the poll points of main.c and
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
   from the frame, mirrored about the centre lines, which are two pixels wide
   (x 255-256, y 170-171). Half the screen is 254 by 169 pixels, which no
   square divides: the squares on the centre lines are 30 by 29. */
#define GRID        28

/* p a grid line of a side of n pixels whose centre lines are c and c + 1. */
static int on_grid(int p, int n, int c)
{
    int q = p <= c ? p - 1 : n - 2 - p;  /* from the near frame line */

    if (p == c || p == c + 1)
        return 1;
    return q >= 0 && q % GRID == 0 && q < c - GRID / 2;
}

static void grid_line(unsigned y, uint8_t *buf)
{
    int x;

    if (y == 0 || y == LINES - 1)
        return;
    if (on_grid((int)y, LINES, 170)) {
        memset(buf, 0xFF, LINE_BYTES);
        buf[0] = 0x7F;
        buf[LINE_BYTES - 1] = 0xFE;
        return;
    }
    for (x = 1; x < WIDTH - 1; x++)
        if (on_grid(x, WIDTH, 255))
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

static const char *const caption[4] = {
    "Pattern 1 of 4: grid, for size and centring",
    "Pattern 2 of 4: circles, for shape",
    "Pattern 3 of 4: fine dots, for focus",
    "Pattern 4 of 4: white, for brightness",
};

static unsigned len(const char *s)
{
    unsigned n = 0;

    while (s[n])
        n++;
    return n;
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
        put_line(y, buf);
    }
    centred(14, caption[k - 1]);       /* lines 141-160: between two grid lines */
    centred(15, k < 4 ? "Press the interrupt button for the next pattern"
                      : "Press the interrupt button to go back to the tests");
}

/* A press waiting: the four patterns, a press each, then the report back.
   The wait for a press is the user's and has no bound: power off ends it as
   a press does (design 5.8). 1 when the patterns were shown. */
int patterns_poll(void)
{
    unsigned k;

    if (!presses)
        return 0;
    for (k = 1; k <= 4; k++) {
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
