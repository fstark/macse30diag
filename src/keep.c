/* keep.c: what the screen shows of a test, from one pass to the next. A
   test's report is first captured as text; the kept text is the latest
   until the test first fails, then every failing pass merged, so a merged
   screen only shows lines some pass printed.
   See docs/m6-passes/PASSES_DESIGN.md, sections 5.2 and 6.2. */
#include "diag.h"

static const char not_tested[] = "not tested:";
static const char no_answer[] = "no answer";

static int same(const char *a, const char *b)
{
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

static int starts(const char *s, const char *head)
{
    while (*head)
        if (*s++ != *head++)
            return 0;
    return 1;
}

static int has_line(const struct capture *c, const char *line)
{
    unsigned i;

    for (i = 0; i < c->nlines; i++)
        if (same(c->line[i], line))
            return 1;
    return 0;
}

/* A failing pass's lines into the kept ones: the new ones before the first
   "not tested:" line; a "not tested:" line that pass lacks goes, since that
   pass tested it. */
static void merge(struct capture *k, const struct capture *now)
{
    unsigned i, j, at;

    for (i = 0; i < k->nlines;) {
        if (starts(k->line[i], not_tested) && !has_line(now, k->line[i])) {
            for (j = i; j + 1 < k->nlines; j++)
                memcpy(k->line[j], k->line[j + 1], sizeof k->line[0]);
            k->nlines--;
        } else {
            i++;
        }
    }
    for (i = 0; i < now->nlines; i++) {
        if (has_line(k, now->line[i]) || k->nlines == KEPT_LINES)
            continue;
        for (at = 0; at < k->nlines && !starts(k->line[at], not_tested); at++)
            ;
        for (j = k->nlines; j > at; j--)
            memcpy(k->line[j], k->line[j - 1], sizeof k->line[0]);
        memcpy(k->line[at], now->line[i], sizeof k->line[0]);
        k->nlines++;
    }
    memcpy(k->found, now->found, sizeof k->found);
    k->verdict = now->verdict;
}

/* After a test of this pass (design 5.2). sticky: a "not tested" result does
   not replace what is shown (Main RAM, once the cell test found a fault). */
int keep(struct kept *k, const struct capture *now, int sticky)
{
    int fault = now->verdict == V_FAIL[0];
    uint32_t had = k->failed;

    if (fault || now->verdict == V_OK[0]) {
        k->ran++;
        if (fault) {
            k->failed++;
            k->last = pass_number;
        }
    }
    if (!had) {
        if (!(sticky && now->verdict == V_SKIP[0]))
            k->c = *now;
        return fault;
    }
    if (!fault)
        return 0;
    if (same(k->c.found, no_answer) != same(now->found, no_answer))
        k->no_answer = 1;
    merge(&k->c, now);
    return 1;
}

/* "came and went: failed in 2 of 15 passes, last in pass 9", or without its
   first words when that does not fit (design 6.2). */
static void came_and_went(const struct kept *k)
{
    char line[80], *p, *rest;
    unsigned n;

    p = put_str(line, "came and went: ");
    rest = p;
    p = put_str(p, "failed in ");
    p = put_dec(p, k->failed);
    p = put_str(p, " of ");
    p = put_dec(p, k->ran);
    p = put_str(p, " passes, last in pass ");
    put_dec(p, k->last);
    for (n = 0; line[n]; n++)
        ;
    evidence(n <= COLUMNS - COL_EVIDENCE ? line : rest);
}

int draw_kept(const struct kept *k, int force_fail)
{
    char verdict[2];
    unsigned i;

    if (!k->c.verdict)
        return 0;
    /* x when forced (the cell test's fault), ~ when the test also passed in
       some pass (M7: docs/m7-real/REAL_DESIGN.md 5.4), else as kept. */
    if (force_fail)
        verdict[0] = V_FAIL[0];
    else if (k->failed && k->failed < k->ran)
        verdict[0] = V_CAME[0];
    else
        verdict[0] = k->c.verdict;
    verdict[1] = 0;
    if (k->c.row >= 0)
        report_row(k->c.row, k->c.name, k->c.found, verdict);
    else
        report_line(k->c.name, k->c.found, verdict);
    for (i = 0; i < k->c.nlines; i++)
        evidence(k->c.line[i]);
    if (k->no_answer && !same(k->c.found, no_answer))
        evidence("no answer in some passes");
    if (k->failed && k->failed < k->ran)
        came_and_went(k);
    return verdict[0] == V_FAIL[0] || verdict[0] == V_CAME[0];
}
