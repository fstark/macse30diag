/* text.c: the report's lines, drawn through text_at (crt.S), which uses the
   one glyph routine of M1. See docs/m2-vias/VIAS_DESIGN.md, section 6. */
#include "diag.h"

static int next_row;    /* the next free row; 0 means ROW_FIRST */
static int overflowed;  /* a line did not fit: ROW_LAST says so */

static const char blank[COLUMNS + 1] =
    "                                                            ";

char *put_str(char *p, const char *s)
{
    while (*s)
        *p++ = *s++;
    *p = 0;
    return p;
}

char *put_dec(char *p, uint32_t v)
{
    char digits[10];
    int n = 0;

    do {
        digits[n++] = (char)('0' + v % 10);
        v /= 10;
    } while (v);
    while (n)
        *p++ = digits[--n];
    *p = 0;
    return p;
}

/* The next free row, or -1 past ROW_LAST: then, once, ROW_LAST becomes
   "and more not shown" (docs/m3-ram/RAM_DESIGN.md, section 6). */
static int take_row(void)
{
    if (next_row == 0)
        next_row = ROW_FIRST;
    if (next_row > ROW_LAST) {
        if (!overflowed) {
            overflowed = 1;
            text_at(ROW_LAST, 0, blank);
            text_at(ROW_LAST, 2, "and more not shown");
        }
        return -1;
    }
    return next_row++;
}

/* name at column 0, found at COL_FOUND, the verdict ending at the last column */
void report_line(const char *name, const char *found, const char *verdict)
{
    int row = take_row();
    int len = 0;

    if (row < 0)
        return;
    while (verdict[len])
        len++;
    text_at(row, 0, name);
    text_at(row, COL_FOUND, found);
    text_at(row, COLUMNS - len, verdict);
}

/* One evidence line about a chip pin: "UE10 pin 17 (D29)" then what, which
   carries its own separator: ": reads 0 whatever is written", " has no
   effect" (docs/m5-rest/REST_DESIGN.md, section 6). */
void pin_evidence(const char *pos, uint8_t pin, const char *signal, const char *what)
{
    char line[COLUMNS + 1], *p;

    p = put_str(line, pos);
    p = put_str(p, " pin ");
    p = put_dec(p, pin);
    p = put_str(p, " (");
    p = put_str(p, signal);
    p = put_str(p, ")");
    put_str(p, what);
    evidence(line);
}

void evidence(const char *text)
{
    int row = take_row();

    if (row >= 0)
        text_at(row, 2, text);
}

void summary(int faults)
{
    char line[COLUMNS + 1];
    char *p = line;

    if (faults == 0) {
        p = put_str(p, "No fault.");
    } else {
        p = put_dec(p, (uint32_t)faults);
        p = put_str(p, faults == 1 ? " fault." : " faults.");
    }
    put_str(p, " Nothing more is tested in this version.");
    text_at(ROW_SUMMARY, 0, line);
}
