/* main.c: the passes: steps 4 to 6 again and again, until power off. Each
   test runs on this pass's results, its report is captured, kept and drawn
   from what is kept. See docs/m2-vias/VIAS_DESIGN.md, section 5.2, and
   docs/m6-passes/PASSES_DESIGN.md, sections 5.1 and 5.2. */
#include "diag.h"

volatile uint32_t pass_number;  /* the pass running, from 1: the bench watches it */
volatile uint32_t pass_limit;   /* the bench's stop: 0 on the board, never written here */

/* This pass's results: the later tests of the pass read them (rule 1). */
static struct result r1, r2, rs, rz;
static struct ram_result rr;
static struct sound_result snd;
static struct swim_result sw;
static struct rtc_result rt;
static struct adb_result ad;
static struct fpu_result fp;
static struct vrom_result vr;
static struct vcheck_result vc;

/* What the screen shows of each test, and the capture of the one just run. */
static struct kept kvc, k1, k2, kr, ks, kz, ksnd, ksw, krt, kad, kfp, kvr;
static struct capture now;

/* The once-only actions: done the first time their test gets to them. */
static int toned_once, drives_once, protected_once;
static uint8_t first_drives;

#define CAPTURE(report)     (capture_begin(&now), (void)(report), capture_end())

static int rom_fault;

/* Main RAM's line: a cross too when the cell test found a fault, its lines
   after the line test's (design 6.3). */
static int draw_ram(void)
{
    int fault = draw_kept(&kr, cells_fault());

    cells_report();
    return fault;
}

/* Every kept result drawn again, in the report's order: the cell test found
   something. A row written with the same text does not change. */
static void redraw(void)
{
    static struct kept *const order[] = { &k1, &k2 };
    static struct kept *const rest[] = { &ks, &kz, &ksnd, &ksw, &krt, &kad, &kfp, &kvr };
    int faults = rom_fault;
    unsigned i;

    report_begin();
    faults += draw_kept(&kvc, 0);
    for (i = 0; i < 2; i++)
        faults += draw_kept(order[i], 0);
    faults += draw_ram();
    for (i = 0; i < sizeof rest / sizeof rest[0]; i++)
        faults += draw_kept(rest[i], 0);
    report_end();
    summary(faults);
}

static int one_pass(void)
{
    int faults = rom_fault;

    report_begin();
    if (pass_number > 1) {                 /* video RAM's lines: pass 1 had the full test */
        vcheck(&vc);
        CAPTURE(vcheck_report(&vc));
        keep(&kvc, &now, 0);
    }
    faults += draw_kept(&kvc, 0);
    scc_reset();                           /* first: no stray SCC interrupt in the VIA tests */
    walk(&via1_chip, &r1);
    walk(&via2_chip, &r2);
    via_timers(&via1_chip, &r1, &via2_chip, &r2);
    via1_chip.extra(&via1_chip, &r1);      /* the interrupt tests, through the table */
    via2_chip.extra(&via2_chip, &r2);
    CAPTURE(chip_report(&via1_chip, &r1));
    keep(&k1, &now, 0);
    faults += draw_kept(&k1, 0);
    CAPTURE(chip_report(&via2_chip, &r2));
    keep(&k2, &now, 0);
    faults += draw_kept(&k2, 0);

    ram_test(&r1, &r2, &rr);
    CAPTURE(ram_report(&rr, 0));           /* its tally: the line test only */
    keep(&kr, &now, cells_fault());
    faults += draw_ram();

    scc_via1 = &r1;
    walk(&scc_chip, &rs);
    scc_chip.extra(&scc_chip, &rs);
    CAPTURE(chip_report(&scc_chip, &rs));
    keep(&ks, &now, 0);
    faults += draw_kept(&ks, 0);

    walk(&scsi_chip, &rz);
    scsi_chip.extra(&scsi_chip, &rz);
    CAPTURE(chip_report(&scsi_chip, &rz));
    keep(&kz, &now, 0);
    faults += draw_kept(&kz, 0);

    sound_test(&r1, &r2, !toned_once, &snd);
    toned_once |= snd.toned;
    snd.toned = (uint8_t)toned_once;       /* the tone line stays */
    CAPTURE(sound_report(&snd));
    keep(&ksnd, &now, 0);
    faults += draw_kept(&ksnd, 0);

    swim_test(&r1, !drives_once, &sw);
    if (drives_once) {
        sw.drives = first_drives;
    } else if (sw.drives != 0xFF) {
        drives_once = 1;
        first_drives = sw.drives;
    }
    CAPTURE(swim_report(&sw));
    keep(&ksw, &now, 0);
    faults += draw_kept(&ksw, 0);

    rtc_test(&r1, !protected_once, &rt);
    protected_once |= !rt.needs;
    CAPTURE(rtc_report(&rt));
    keep(&krt, &now, 0);
    faults += draw_kept(&krt, 0);

    adb_test(&r1, &ad);
    CAPTURE(adb_report(&ad));
    keep(&kad, &now, 0);
    faults += draw_kept(&kad, 0);

    CAPTURE(fpu_report(fpu_test(&fp) == 0, &fp));
    keep(&kfp, &now, 0);
    faults += draw_kept(&kfp, 0);

    vrom_test(&vr);
    CAPTURE(vrom_report(&vr));
    keep(&kvr, &now, 0);
    faults += draw_kept(&kvr, 0);

    report_end();
    return faults;
}

void c_main(int fault)
{
#ifdef PROBE
    probe_main();                          /* the investigation ROM: make probe */
#endif
    rom_fault = fault;
    kvc.ran = 1;                           /* video RAM's power-on test passed */
    zone_frame();
    cells_zone();                          /* "RAM cells: start after the first pass" */
    for (pass_number = 1;; pass_number++) {
        title_pass(pass_number);
        if (pass_number > 1)
            cells_zone();                  /* paused */
        summary(one_pass());
        if (pass_number == pass_limit)
            stop();
        cells_slice(&rr, redraw);
    }
}
