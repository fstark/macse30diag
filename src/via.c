/* via.c: the VIAs: their table entries, timers and interrupt test.
   See docs/m2-vias/VIAS_DESIGN.md, sections 2, 5.3 to 5.5. */
#include "diag.h"

/* Until the interrupt test (phase 4 of M2). */
static void via_extra(const struct chip *c, struct result *r)
{
    (void)c;
    (void)r;
}

/* Register n at base + n * 0x200: RS0-RS3 are A9-A12 (macii.cpp:504-505).
   MAME maps the VIAs at 0x50000000 and 0x50002000 with the F mirrored
   (macii.cpp:898-899); 0x50F0xxxx is said to be Apple's (design, unverified
   fact 1). The writes of set[] carry bits 3, 5, 7 only, and IER's. */
#define VIA_TABLE(NAME, BASE, LEVEL)                                        \
    {                                                                       \
        .extra = via_extra, .name = NAME, .base = BASE, .stride = 0x200,    \
        .level = LEVEL, .walk_reg = 6, .far_reg = 8,                        \
        .set = { { 6, 0x28 }, { 7, 0x88 }, { 14, 0x87 } },                  \
        .lines = { { 0, 6, 7 }, { 1, 12, 14 }, { 2, 2, 6 }, { 2, 3, 7 },    \
                   { 3, 6, 14 } },                                          \
        .undo_reg = 14, .undo_value = 0x07,                                 \
    }

const struct chip via1_chip __attribute__((aligned(4))) = VIA_TABLE("VIA1", 0x50F00000, 1);
const struct chip via2_chip __attribute__((aligned(4))) = VIA_TABLE("VIA2", 0x50F02000, 2);
