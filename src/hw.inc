| hw.inc: the addresses and the screen geometry M1 uses.
| Sources: docs/m1-hello/HELLO_DESIGN.md, sections 2 and 3 (MAME tag mame0289).

| The ROM: 256K at 0x40000000 (macii.cpp:895). The last long holds the CRC-32.
#define ROM_BASE        0x40000000
#define ROM_SIZE        0x40000
#define CRC_OFFSET      0x3FFFC
#define CRC_STORED      0x4003FFFC      /* ROM_BASE + CRC_OFFSET */

| Video RAM: 64K at 0xFE000000 (macii.cpp:914). Page 2 is shown after reset
| (macii.cpp:439, 760); the picture starts 0x40 into it (macii.cpp:214-233).
#define VRAM            0xFE000000
#define VRAM_SIZE       0x10000
#define PAGE2           0xFE008000
#define PAGE_SIZE       0x8000
#define PIC             0xFE008040

| The screen: 64 bytes a line, a text row is 10 lines (M7: 34 rows of 10,
| lines 1 to 340 of the picture; docs/m7-real/REAL_DESIGN.md 5.2).
#define LINE            64
#define ROWSTRIDE       640
#define TEXT0           0xFE008080      /* PIC + LINE: row 0, column 0 */

| The workspace, from M2: page 1 of video RAM. .bss from VRAM up (rom.ld),
| the stack from STACK_TOP down, 4K. docs/m2-vias/VIAS_DESIGN.md, section 3.
#define STACK_TOP       0xFE008000
#define STACK_LOW       0xFE007000
