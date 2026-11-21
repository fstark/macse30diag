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

        | Phase 1: fill page 2 with black, the sign that the code runs.
        lea     PAGE2,%a0
        moveq   #-1,%d0
        move.w  #PAGE_SIZE/4-1,%d1
1:      move.l  %d0,(%a0)+
        dbra    %d1,1b

halt:   stop    #0x2700
        bra     halt
