/* diag.h: the C side of the ROM. See docs/m2-vias/VIAS_DESIGN.md, section 4. */
#ifndef DIAG_H
#define DIAG_H

#include <stdint.h>

/* The report's rows, as M1's assembly lays them out. */
#define ROW_FIRST   6       /* the first row after Video RAM */
#define ROW_LAST    38      /* the last row of tests */
#define ROW_SUMMARY 40
#define COL_FOUND   18
#define COLUMNS     60

/* crt.S */
void text_at(int row, int col, const char *s);
void set_ipl(int level);
void busy_loop(uint32_t n);
void stop(void) __attribute__((noreturn));

/* text.c */
char *put_str(char *p, const char *s);
char *put_dec(char *p, uint32_t v);
void report_line(const char *name, const char *found, const char *verdict);
void evidence(const char *text);
void summary(int faults);

/* lib.c: GCC may call these even in a freestanding build. */
void *memset(void *d, int c, unsigned long n);
void *memcpy(void *d, const void *s, unsigned long n);

/* main.c */
void c_main(int rom_fault) __attribute__((noreturn));

#endif
