/* diag.h: the C side of the ROM. See docs/m2-vias/VIAS_DESIGN.md, section 4. */
#ifndef DIAG_H
#define DIAG_H

#include <stdint.h>

/* The report's rows, as M1's assembly lays them out; from M6 the RAM zone
   takes the two rows above the summary's rule (docs/m6-passes/
   PASSES_DESIGN.md, section 4); from M7 34 rows of 10 lines
   (docs/m7-real/REAL_DESIGN.md 4). */
#define ROW_TITLE   1
#define ROW_FIRST   6       /* the first row after Video RAM */
#define ROW_LAST    28      /* the last row of tests */
#define ZONE_RULE   29      /* the RAM zone's divider */
#define ZONE_ROW    30      /* the RAM zone */
#define ROW_SUMMARY 32
#define COLUMNS     60

/* A test's line: the verdict, then its name, then what was found; evidence
   lines under it (M7: docs/m7-real/REAL_DESIGN.md 4). */
#define COL_VERDICT  0
#define COL_NAME     2
#define COL_FOUND    20
#define COL_EVIDENCE 4

/* The verdicts, one glyph each in the first column (tools/font.py): passed,
   failed (or no answer), not tested. */
#define V_OK        "\x0e"
#define V_FAIL      "\x0f"
#define V_SKIP      "\x10"
#define V_CAME      "~"     /* failed in some passes, passed in others (M7) */
#define V_FULL      "\x11"  /* the RAM zone's bar: done, to do */
#define V_EMPTY     "\x12"

/* crt.S */
void text_at(int row, int col, const char *s);
void set_ipl(int level);
void busy_loop(uint32_t n);
void stop(void) __attribute__((noreturn));

int  probe_read8(const volatile uint8_t *p);      /* the byte, or -1 on a bus error */
int  probe_write8(volatile uint8_t *p, uint8_t v); /* 0, or -1 on a bus error */
int  probe_read32(const volatile uint32_t *p, uint32_t *v);  /* 0, or -1 on a bus error */
int  probe_write32(volatile uint32_t *p, uint32_t v);        /* 0, or -1 */
void icache(int on);                              /* the instruction cache on or off */
extern volatile uint32_t irq_count;               /* interrupts taken */
extern volatile uint8_t  irq_levels;              /* bit n: one came at level n */

/* text.c */
char *put_str(char *p, const char *s);
char *put_dec(char *p, uint32_t v);
void report_line(const char *name, const char *found, const char *verdict);
void evidence(const char *text);
void pin_evidence(const char *pos, uint8_t pin, const char *signal, const char *what);
void report_row(int row, const char *name, const char *found, const char *verdict);
void report_begin(void);            /* the pass's rows start at ROW_FIRST again */
void report_end(void);              /* rows from the next one to ROW_LAST blanked */
void title_pass(uint32_t n);        /* "PASS n" at the end of the title row */
void zone_frame(void);              /* the RAM zone's divider */
void zone_text(const char *left, const char *right);   /* the zone's row, whole */
void zone_again(void);              /* the zone's last text again (M7) */
void summary(int faults);

/* keep.c: what the screen shows of a test, kept as the text its report
   printed. See docs/m6-passes/PASSES_DESIGN.md, sections 4 and 5.2. */
#define KEPT_LINES  20
struct capture {
    int8_t  row;                /* the fixed row, or -1: the next free row */
    char    verdict;            /* V_OK, V_FAIL or V_SKIP's code; 0: nothing printed */
    uint8_t nlines;
    char    name[20], found[COLUMNS - COL_FOUND + 1];
    char    line[KEPT_LINES][COLUMNS - 1];
};
struct kept {
    struct capture c;           /* what the screen shows */
    uint32_t ran, failed, last; /* passes it got a verdict, got a cross, the last cross */
    uint8_t  no_answer;         /* "no answer" in some failing passes, not in the one shown */
};
void capture_begin(struct capture *c);  /* lines go into c, not on the screen */
void capture_end(void);
int  keep(struct kept *k, const struct capture *now, int sticky);   /* 1 if now is a cross */
int  draw_kept(const struct kept *k, int force_fail);              /* 1 if drawn with a cross */

/* walk.c: the register walk, for any chip of the table.
   See docs/m2-vias/VIAS_DESIGN.md, section 5.3, and
   docs/m4-scc-scsi/SCC_SCSI_DESIGN.md, section 4. */
struct result;
struct chip {
    void (*extra)(const struct chip *, struct result *);  /* first: the case exception taps it */
    const char *name;            /* "VIA1" */
    const char *position;        /* "UK12": where the board prints it */
    int  (*rd)(const struct chip *, unsigned reg);           /* the byte, or -1: a bus error */
    int  (*wr)(const struct chip *, unsigned reg, uint8_t v); /* 0, or -1 */
    void (*found)(const struct chip *, const struct result *, char *out);  /* what was found */
    void (*more)(const struct chip *, const struct result *);  /* its own evidence lines */
    uint8_t  (*line_check)(const struct chip *);   /* more register lines, or 0 */
    uint32_t base;               /* the address of register 0 */
    uint16_t stride;             /* bytes from one register to the next */
    uint8_t  level;              /* its interrupt level */
    uint8_t  walk_reg[8];        /* the register that holds data bit n */
    uint8_t  walk_mask[8];       /* the bits walk_reg[n] may hold: the walk writes only these */
    uint8_t  far_reg;            /* takes the opposite value: write-only or harmless */
    uint8_t  probe_bits;         /* two bits: does it answer */
    uint8_t  nset, nlines, nundo;
    struct { uint8_t reg, value; } set[3];       /* the register line check's writes */
    struct { uint8_t line, a, b; } lines[5];     /* line has no effect when a and b read alike */
    struct { uint8_t reg, value; } undo[2];      /* undoes set[], in order */
    const char *line_names[4];   /* the chip's register-select pins, by line */
    const char *untested;        /* what a line or data fault leaves untested */
};

enum { NO_ANSWER = 1, LINES_FAIL = 2, DATA_FAIL = 4, TIMERS_FAIL = 8, T2_STOPPED = 16, IRQ_FAIL = 32 };

struct result {
    uint8_t  flags;
    uint8_t  lines_bad;          /* bit n: register line RSn has no effect */
    uint8_t  zero, one;          /* data bits read 0 / 1 whatever is written */
    uint8_t  pair;               /* bit 7: a pair; bits 0-2 and 3-5: its bits */
    uint32_t t1, t2;             /* counts over the loop; 0 when not measured */
    uint8_t  timer_why;          /* which timer line: enum below */
    uint32_t other;              /* the other count the timer line quotes */
    const char *other_name;      /* the other VIA, for WHY_OTHER_VIA */
    uint8_t  irq_why, irq_level; /* which interrupt line, and the level seen */
    uint32_t clock100;           /* the SCC's clock, in 100 Hz units; 0 when not measured */
    uint8_t  clock_why, loop_why, loop_sent, loop_got;   /* the SCC's findings */
    uint32_t bus_idle_on;        /* SCSI: lines on with nothing driving them */
    uint32_t bus_off;            /* SCSI: lines that stay off when driven */
    uint8_t  bus_driven_only;    /* SCSI: not terminated: only driving was tested */
    uint8_t  npairs;             /* SCSI: lines that move together */
    uint8_t  pair_a[6], pair_b[6];
};

enum { WHY_T1_STOPPED = 1, WHY_DISAGREE = 2, WHY_RATE = 4, WHY_OTHER_VIA = 8 };
enum { IRQ_STUCK = 1, IRQ_NEVER = 2, IRQ_LEVEL = 3 };

/* walk.c: the register walk's evidence lines, for a chip's own report */
void walk_evidence(const struct chip *c, const struct result *r);

static inline volatile uint8_t *chip_reg(const struct chip *c, unsigned n)
{
    return (volatile uint8_t *)(c->base + (uint32_t)n * c->stride);
}

void walk(const struct chip *c, struct result *r);
int  chip_report(const struct chip *c, const struct result *r);  /* draws; 1 if a fault */

/* via.c */
extern const struct chip via1_chip, via2_chip;

/* scc.c, scsi.c */
extern const struct chip scc_chip;
extern const struct result *scc_via1;    /* VIA1's result: is its timer 2 usable */
extern const struct chip scsi_chip;
extern int scsi_reset_done;          /* the bus reset was pulsed, once */
void scc_reset(void);
extern const uint32_t via_ticks;     /* MAME's count per loop: the rate's reference */
uint32_t via_khz(uint32_t t);        /* that count as the VIA clock, in kHz */
void via_timers(const struct chip *a, struct result *ra, const struct chip *b, struct result *rb);
void via_interrupt(const struct chip *c, struct result *r);
uint32_t via_counter(const struct chip *c, unsigned lo, unsigned hi);   /* a 16-bit timer */
int via1_usable(const struct result *r);   /* answered, lines and data passed, timer 2 counts */
int via2_usable(const struct result *r);   /* answered, lines and data passed */

/* ram.c: step 5. See docs/m3-ram/RAM_DESIGN.md, sections 4 to 6. */
struct bank {
    uint8_t  present;           /* some data bit follows writes */
    uint8_t  code;              /* chip size 0-3: 256K, 1M, 4M, 16Mbit */
    uint32_t base, size;        /* size = 4 SIMMs */
    uint32_t zero, one;         /* data bits read 0 / 1 whatever is written */
    uint8_t  has_pair;          /* two data bits move together */
    uint8_t  pair_lo, pair_hi;  /* their CPU data bits, lo < hi */
    uint32_t lines_bad;         /* bit k: address line k has no effect */
};
struct ram_result {
    uint8_t needs;              /* bit 0: VIA1, bit 1: VIA2; then not tested */
    struct bank a, b;
};
void ram_test(const struct result *via1, const struct result *via2, struct ram_result *r);
int  ram_report(const struct ram_result *r, int cells_fault);   /* draws; 1 if a fault */

/* sound.c: the sound chip (UE10). See docs/m5-rest/REST_DESIGN.md, 5.2. */
struct sound_result {
    uint8_t  flags;              /* NO_ANSWER, LINES_FAIL, DATA_FAIL */
    uint8_t  via1;               /* VIA1 could be used: the tone's pace */
    uint8_t  zero, one, pair;    /* data bits, as struct result */
    uint16_t lines_bad;          /* bit k: A<k> has no effect */
    uint8_t  toned;              /* the tone was played */
};
void sound_test(const struct result *via1, const struct result *via2, int tone, struct sound_result *r);
int  sound_report(const struct sound_result *r);       /* draws; 1 if a fault */

/* swim.c: the floppy controller (UJ11) and its drives. REST_DESIGN.md, 5.3. */
struct swim_result {
    struct result walk;          /* lines_bad (A0-A3), zero, one, pair, flags */
    uint8_t why;                 /* 1: does not switch to its newer mode */
    uint8_t drives;              /* bit 0: J8, bit 1: J6; 0xFF: not tested */
};
extern const struct chip swim_chip;
void swim_test(const struct result *via1, int ask_drives, struct swim_result *r);
int  swim_report(const struct swim_result *r);         /* draws; 1 if a fault */

/* rtc.c: the clock chip (UK4). REST_DESIGN.md, 5.4. */
struct rtc_result {
    uint8_t  needs;              /* 1: VIA1 cannot be used */
    uint8_t  ticked, one_hz;     /* the seconds advanced; CA2 fell */
    uint8_t  odd;                /* some read was neither 0 nor all ones */
    uint32_t seconds;            /* the last value read, seconds since 1904 */
};
void rtc_test(const struct result *via1, int protect, struct rtc_result *r);
int  rtc_report(const struct rtc_result *r);           /* draws; 1 if a fault */

/* adb.c: ADB (UL11). REST_DESIGN.md, 5.5. */
struct adb_result {
    uint8_t needs, answers;      /* VIA1 cannot be used; the controller clocked a byte */
    uint8_t why;                 /* adb.c: PB3 stays on, a reply never ends */
    uint8_t answered, garbled;   /* bit 0: keyboard, bit 1: mouse */
    uint8_t reply[2][2];         /* the keyboard's and the mouse's two bytes, for M7 */
};
void adb_test(const struct result *via1, struct adb_result *r);
int  adb_report(const struct adb_result *r);           /* draws; 1 if a fault */

/* fpu.S, fpu.c: the FPU (UI5). REST_DESIGN.md, 5.6. */
struct fpu_result {
    uint32_t zero, one;          /* FPIAR bits that read 0 / 1 whatever is written */
    int32_t  product;            /* 3 x 7, through FP0 */
    int32_t  pi10000;            /* pi x 10000, rounded */
};
int  fpu_test(struct fpu_result *r);                   /* 0, or -1: the FPU does not answer */
int  fpu_report(int answered, const struct fpu_result *r);   /* draws; 1 if a fault */

/* vrom.c: the video ROM (UK6). REST_DESIGN.md, 5.7. */
struct vrom_result {
    uint8_t  flags;              /* NO_ANSWER, LINES_FAIL, DATA_FAIL; vrom.c: no block, checksum */
    uint8_t  zero, one;          /* data bits that always read 0 / 1 */
    uint16_t lines_bad;          /* bit k: A<k> has no effect */
    uint32_t crc, stored;        /* computed (0: not), and the block's */
};
void vrom_test(struct vrom_result *r);
int  vrom_report(const struct vrom_result *r);         /* draws; 1 if a fault */

/* vcheck.S, vcheck.c: video RAM's lines in the passes after the first.
   See docs/m6-passes/PASSES_DESIGN.md, sections 5.4 and 6.5. */
struct vcheck_result {
    uint8_t  zero, one;          /* D24 + n: read 0 / 1 whatever is written */
    uint16_t lines_bad;          /* bit k: address line k has no effect */
};
void vcheck(struct vcheck_result *r);
int  vcheck_report(const struct vcheck_result *r);     /* row 5 and its evidence; 1 if a fault */

/* cells.c: the cell test, a slice after each pass, and its RAM zone.
   See docs/m6-passes/PASSES_DESIGN.md, sections 5.5, 6.3 and 6.4. */
void cells_slice(const struct ram_result *now, void (*redraw)(void));
void cells_zone(void);              /* the zone between two slices */
int  cells_fault(void);             /* a wrong read, or a bank that stopped answering */
void cells_report(void);            /* its evidence lines, under Main RAM */

/* crt.S: fn(arg) as one probe: 0, or -1 on a bus error or exception in it */
int  probe_call(void (*fn)(void *), void *arg);

/* lib.c: GCC may call these even in a freestanding build. */
void *memset(void *d, int c, unsigned long n);
void *memcpy(void *d, const void *s, unsigned long n);

/* main.c: the passes. pass_limit is the bench's stop: 0 on the board. */
extern volatile uint32_t pass_number, pass_limit;
void c_main(int rom_fault, uint32_t crc_read) __attribute__((noreturn));

/* crt.S, patterns.c: the interrupt button's patterns (M7: docs/m7-real/
   REAL_DESIGN.md 4, 5.8, 5.9). */
#define CRC_STORED_AT 0x4003FFFC    /* hw.inc CRC_STORED: the image's last long */
void screen_frame(void);            /* page 2 cleared, the frame, the title */
extern volatile uint32_t presses;   /* counted by nmi */
extern const uint8_t font[];        /* build/font.S: 128 glyphs of 10 bytes */
int  patterns_poll(void);           /* a press waiting? the patterns; 1 if shown */
void patterns_redraw(void (*redraw)(void));     /* what brings the report back */


#endif
