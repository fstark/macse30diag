/* vcheck.c: the Video RAM line in the passes after the first (vcheck.S runs
   the checks): written at row 5, where M1 drew it, with the same evidence
   lines. See docs/m6-passes/PASSES_DESIGN.md, section 6.5. */
#include "diag.h"

#define VRAM_ROW    5

/* Video RAM's data lines D24 + n: UC7 holds D24-D27, UC6 D28-D31, on pins 5,
   6, 19, 20 (report.S, vram_pins: schematic, "Video Interface"). */
static const uint8_t pin[8] = { 5, 6, 19, 20, 5, 6, 19, 20 };
static const char *const signal[8] = { "D24", "D25", "D26", "D27", "D28", "D29", "D30", "D31" };

int vcheck_report(const struct vcheck_result *r)
{
    static const char *const what[3] = {
        ": reads 0 whatever is written", ": reads 1 whatever is written", ": does not follow writes",
    };
    char line[COLUMNS + 1], *p;
    int fault = r->zero || r->one || r->lines_bad;
    unsigned kind, n, k;

    report_row(VRAM_ROW, "Video RAM", "64K in UC6, UC7", fault ? V_FAIL : V_OK);
    for (kind = 0; kind < 3; kind++) {           /* M1's order: 0, then 1, then neither */
        for (n = 0; n < 8; n++) {
            int z = r->zero >> n & 1, o = r->one >> n & 1;

            if ((kind == 0 && z && !o) || (kind == 1 && o && !z) || (kind == 2 && z && o))
                pin_evidence(n < 4 ? "UC7" : "UC6", pin[n], signal[n], what[kind]);
        }
    }
    for (k = 0; k < 16; k++) {
        if (!(r->lines_bad >> k & 1))
            continue;
        p = put_str(line, "address line ");
        p = put_dec(p, k);
        put_str(p, " has no effect");
        evidence(line);
    }
    return fault;
}
