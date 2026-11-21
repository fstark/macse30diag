/* main.c: the steps after video RAM, then the summary.
   See docs/m2-vias/VIAS_DESIGN.md, section 5.2. */
#include "diag.h"

void c_main(int rom_fault)
{
    int faults = rom_fault;

    summary(faults);
    stop();
}
