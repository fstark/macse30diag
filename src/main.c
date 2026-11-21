/* main.c: the passes: steps 4 to 6 again and again, until power off.
   See docs/m2-vias/VIAS_DESIGN.md, section 5.2, and
   docs/m6-passes/PASSES_DESIGN.md, section 5.1. */
#include "diag.h"

volatile uint32_t pass_number;  /* the pass running, from 1: the bench watches it */
volatile uint32_t pass_limit;   /* the bench's stop: 0 on the board, never written here */

static struct result r1, r2, rs, rz;
static struct ram_result rr;
static struct sound_result snd;
static struct swim_result sw;
static struct rtc_result rt;
static struct adb_result ad;
static struct fpu_result fp;
static struct vrom_result vr;

static void one_pass(int rom_fault)
{
    int faults = rom_fault;

    report_begin();
    scc_reset();                           /* first: no stray SCC interrupt in the VIA tests */
    walk(&via1_chip, &r1);
    walk(&via2_chip, &r2);
    via_timers(&via1_chip, &r1, &via2_chip, &r2);
    via1_chip.extra(&via1_chip, &r1);      /* the interrupt tests, through the table */
    via2_chip.extra(&via2_chip, &r2);
    faults += chip_report(&via1_chip, &r1);
    faults += chip_report(&via2_chip, &r2);
    ram_test(&r1, &r2, &rr);
    faults += ram_report(&rr);
    scc_via1 = &r1;
    walk(&scc_chip, &rs);
    scc_chip.extra(&scc_chip, &rs);
    faults += chip_report(&scc_chip, &rs);
    walk(&scsi_chip, &rz);
    scsi_chip.extra(&scsi_chip, &rz);
    faults += chip_report(&scsi_chip, &rz);
    sound_test(&r1, &r2, 1, &snd);         /* the tone: on the first pass (every pass until M6) */
    faults += sound_report(&snd);
    swim_test(&r1, &sw);
    faults += chip_report(&swim_chip, &sw.walk);
    rtc_test(&r1, &rt);
    faults += rtc_report(&rt);
    adb_test(&r1, &ad);
    faults += adb_report(&ad);
    faults += fpu_report(fpu_test(&fp) == 0, &fp);
    vrom_test(&vr);
    faults += vrom_report(&vr);
    report_end();
    summary(faults);
}

void c_main(int rom_fault)
{
    zone_frame();
    zone_text("RAM cells: start after the first pass", "");
    for (pass_number = 1;; pass_number++) {
        title_pass(pass_number);
        one_pass(rom_fault);
        if (pass_number == pass_limit)
            stop();
    }
}
