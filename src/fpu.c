/* fpu.c: the FPU's line and its evidence (fpu.S runs the test).
   See docs/m5-rest/REST_DESIGN.md, sections 5.6 and 6. */
#include "diag.h"

/* UI5's pins for D0-D31, from the schematic's data pin matrix. */
static const uint8_t data_pin[32] = {
    3, 2, 1, 68, 67, 66, 65, 64, 62, 60, 59, 58, 57, 56, 55, 54,
    50, 49, 48, 47, 46, 45, 44, 42, 40, 39, 38, 37, 36, 35, 34, 33,
};

#define MAX_PINS    5

int fpu_report(int answered, const struct fpu_result *r)
{
    char line[64], name[4], *p;
    unsigned n, shown = 0, more = 0;
    int fault;

    if (!answered) {
        report_line("FPU UI5", "no answer", V_FAIL);
        return 1;
    }
    fault = r->zero || r->one || r->product != 21 || r->pi10000 != 31416;
    report_line("FPU UI5", "registers, arithmetic", fault ? V_FAIL : V_OK);
    for (n = 0; n < 32; n++) {
        int z = r->zero >> n & 1, o = r->one >> n & 1;

        if (!z && !o)
            continue;
        if (shown == MAX_PINS) {
            more++;
            continue;
        }
        p = put_str(name, "D");
        put_dec(p, n);
        pin_evidence("UI5", data_pin[n], name, z && o ? ": does not follow writes"
                     : z ? ": reads 0 whatever is written" : ": reads 1 whatever is written");
        shown++;
    }
    if (more) {
        p = put_str(line, "and ");
        p = put_dec(p, more);
        put_str(p, more == 1 ? " more pin" : " more pins");
        evidence(line);
    }
    if (r->zero || r->one)
        return 1;                         /* the computation went over the same pins */
    if (r->product != 21) {
        p = put_str(line, "arithmetic wrong: 3 x 7 gave ");
        put_dec(p, (uint32_t)r->product);
        evidence(line);
    }
    if (r->pi10000 != 31416) {
        p = put_str(line, "arithmetic wrong: pi x 10000 gave ");
        put_dec(p, (uint32_t)r->pi10000);
        evidence(line);
    }
    return fault;
}
