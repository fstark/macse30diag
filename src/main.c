/* main.c: the steps after video RAM, then the summary.
   See docs/m2-vias/VIAS_DESIGN.md, section 5.2. */
#include "diag.h"

static struct result r1, r2;
static struct ram_result rr;

void c_main(int rom_fault)
{
    int faults = rom_fault;

    walk(&via1_chip, &r1);
    walk(&via2_chip, &r2);
    via_timers(&via1_chip, &r1, &via2_chip, &r2);
    via1_chip.extra(&via1_chip, &r1);      /* the interrupt tests, through the table */
    via2_chip.extra(&via2_chip, &r2);
    faults += chip_report(&via1_chip, &r1);
    faults += chip_report(&via2_chip, &r2);
    ram_test(&r1, &r2, &rr);
    faults += ram_report(&rr);
    summary(faults);
    stop();
}
