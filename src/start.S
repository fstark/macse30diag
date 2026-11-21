| start.S: the vectors, the reset entry, the sequence of steps 1 to 3, halt.
| See docs/m1-hello/HELLO_DESIGN.md, section 5.1.

#include "hw.inc"
#include "regs.inc"

| The 68030 loads SSP from 0 and PC from 4 (m68kcpu.cpp:870-871), through the
| overlay, which is this image. There is no stack: SSP is 0.
        .section .vectors,"ax"
        .long   0
        .long   start
        .rept   254
        .long   halt
        .endr

        .text
        .globl  start
        .globl  halt
start:  move.w  #0x2700,%sr             | interrupts off (already so after reset)
        CALL1   crc32                   | step 2: CRC_READ
        CALL1   vram_lines              | step 3: VR_ZERO, VR_ONE, VR_ADDR, VR_MISC
        move.l  VR_ZERO,%d0             | the cells only when every line passed
        or.l    VR_ONE,%d0
        or.l    VR_ADDR,%d0
        bne     1f
        CALL1   vram_cells              | the count, CELL1..3, CELLS12, CELLS3
1:
        bra     report                  | level 0: ends in halt

halt:   stop    #0x2700
        bra     halt
