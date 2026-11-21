/* text.c: the report's lines, drawn through text_at (crt.S), which uses the
   one glyph routine of M1. See docs/m2-vias/VIAS_DESIGN.md, section 6. */
#include "diag.h"

static int next_row;    /* the next free row; 0 means ROW_FIRST */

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

static int take_row(void)
{
    if (next_row == 0)
        next_row = ROW_FIRST;
    return next_row++;
}

/* name at column 0, found at COL_FOUND, the verdict ending at the last column */
void report_line(const char *name, const char *found, const char *verdict)
{
    int row = take_row();
    int len = 0;

    while (verdict[len])
        len++;
    text_at(row, 0, name);
    text_at(row, COL_FOUND, found);
    text_at(row, COLUMNS - len, verdict);
}

void evidence(const char *text)
{
    text_at(take_row(), 2, text);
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
