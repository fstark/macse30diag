/* main.c: the steps after video RAM, then the summary.
   See docs/m2-vias/VIAS_DESIGN.md, section 5.2. */
#include "diag.h"

static struct result r1, r2, rs, rz;
static struct ram_result rr;
static struct sound_result snd;
static struct swim_result sw;
static struct rtc_result rt;
static struct adb_result ad;
static struct fpu_result fp;
static struct vrom_result vr;

void c_main(int rom_fault)
{
    int faults = rom_fault;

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
    summary(faults);
    stop();
}
