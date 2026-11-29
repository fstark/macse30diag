/* text.c: the report's lines, drawn through text_at (crt.S), which uses the
   one glyph routine of M1. A row is always written whole, 60 columns, so a
   pass that draws the same text again leaves the screen as it was.
   See docs/m2-vias/VIAS_DESIGN.md, section 6, and
   docs/m6-passes/PASSES_DESIGN.md, section 5.3. */
#include "diag.h"

static int next_row;    /* the next free row; 0 means ROW_FIRST */
static int overflowed;  /* a line did not fit: ROW_LAST says so */
static struct capture *cap;     /* open: the lines go there, not on the screen */

/* The frame's box characters (tools/font.py). */
#define BOX_RULE        '\x07'
#define BOX_TEE_LEFT    '\x08'
#define BOX_TEE_RIGHT   '\x09'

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

static unsigned len(const char *s)
{
    unsigned n = 0;

    while (s[n])
        n++;
    return n;
}

/* A row of COLUMNS spaces; put_at then copies s at column col, cut at the
   edge. */
static void blank_row(char *row)
{
    unsigned i;

    for (i = 0; i < COLUMNS; i++)
        row[i] = ' ';
    row[COLUMNS] = 0;
}

static void put_at(char *row, unsigned col, const char *s)
{
    while (*s && col < COLUMNS)
        row[col++] = *s++;
}

void report_begin(void)
{
    next_row = ROW_FIRST;
    overflowed = 0;
}

void report_end(void)
{
    char row[COLUMNS + 1];

    blank_row(row);
    if (next_row == 0)
        next_row = ROW_FIRST;
    while (next_row <= ROW_LAST)
        text_at(next_row++, 0, row);
}

/* The next free row, or -1 past ROW_LAST: then, once, ROW_LAST becomes
   "and more not shown" (docs/m3-ram/RAM_DESIGN.md, section 6). */
static int take_row(void)
{
    char row[COLUMNS + 1];

    if (next_row == 0)
        next_row = ROW_FIRST;
    if (next_row > ROW_LAST) {
        if (!overflowed) {
            overflowed = 1;
            blank_row(row);
            put_at(row, COL_EVIDENCE, "and more not shown");
            text_at(ROW_LAST, 0, row);
        }
        return -1;
    }
    return next_row++;
}

/* At most n - 1 characters of s, and the end. */
static void copy(char *d, const char *s, unsigned n)
{
    while (*s && n > 1) {
        *d++ = *s++;
        n--;
    }
    *d = 0;
}

void capture_begin(struct capture *c)
{
    memset(c, 0, sizeof *c);
    c->row = -1;
    cap = c;
}

void capture_end(void)
{
    cap = 0;
}

static void capture_line(int row, const char *name, const char *found, const char *verdict)
{
    cap->row = (int8_t)row;
    cap->verdict = verdict[0];
    copy(cap->name, name, sizeof cap->name);
    copy(cap->found, found, sizeof cap->found);
}

/* the verdict, the name and what was found at their columns (M7) */
void report_row(int row, const char *name, const char *found, const char *verdict)
{
    char line[COLUMNS + 1];

    if (cap) {
        capture_line(row, name, found, verdict);
        return;
    }

    blank_row(line);
    put_at(line, COL_VERDICT, verdict);
    put_at(line, COL_NAME, name);
    put_at(line, COL_FOUND, found);
    text_at(row, 0, line);
}

void report_line(const char *name, const char *found, const char *verdict)
{
    int row;

    if (cap) {
        capture_line(-1, name, found, verdict);
        return;
    }
    row = take_row();

    if (row >= 0)
        report_row(row, name, found, verdict);
}

void evidence(const char *text)
{
    char line[COLUMNS + 1];
    int row;

    if (cap) {
        if (cap->nlines < KEPT_LINES)
            copy(cap->line[cap->nlines++], text, sizeof cap->line[0]);
        return;
    }
    row = take_row();

    if (row < 0)
        return;
    blank_row(line);
    put_at(line, COL_EVIDENCE, text);
    text_at(row, 0, line);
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

/* "PASS n" at the right of the title row; it only grows, so nothing is left
   of the last one. */
void title_pass(uint32_t n)
{
    char s[20], *p;

    p = put_str(s, "PASS ");
    put_dec(p, n);
    text_at(ROW_TITLE, COLUMNS - (int)len(s), s);
}

/* The RAM zone's divider, as M1's: the box characters of tools/font.py. */
void zone_frame(void)
{
    char rule[COLUMNS + 5];
    unsigned i;

    rule[0] = BOX_TEE_LEFT;
    for (i = 1; i < COLUMNS + 3; i++)
        rule[i] = BOX_RULE;
    rule[COLUMNS + 3] = BOX_TEE_RIGHT;
    rule[COLUMNS + 4] = 0;
    text_at(ZONE_RULE, -2, rule);
}

/* The zone's last text, kept for the report's return after the patterns
   (M7). */
static char zone_left[COLUMNS + 1], zone_right[COLUMNS + 1];

void zone_again(void)
{
    char row[COLUMNS + 1];

    blank_row(row);
    put_at(row, 0, zone_left);
    put_at(row, COLUMNS - len(zone_right), zone_right);
    text_at(ZONE_ROW, 0, row);
}

void zone_text(const char *left, const char *right)
{
    copy(zone_left, left, sizeof zone_left);
    copy(zone_right, right, sizeof zone_right);
    zone_again();
}

void summary(int faults)
{
    char line[COLUMNS + 1], row[COLUMNS + 1];
    char *p = line;

    if (faults == 0) {
        p = put_str(p, "No fault.");
    } else {
        p = put_dec(p, (uint32_t)faults);
        p = put_str(p, faults == 1 ? " fault." : " faults.");
    }
    put_str(p, " The tests repeat until power off.");
    blank_row(row);
    put_at(row, 0, line);
    text_at(ROW_SUMMARY, 0, row);
}
