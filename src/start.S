| start.S: the vectors, the reset entry, the sequence of steps 1 to 3, halt.
| See docs/m1-hello/HELLO_DESIGN.md, section 5.1.

#include "hw.inc"
#include "regs.inc"

| The 68030 loads SSP from 0 and PC from 4 (m68kcpu.cpp:870-871), through the
| overlay, which is this image. There is no stack: SSP is 0. Every other vector
| leads to a stub that knows its number (docs/m2-vias/VIAS_DESIGN.md, 5.1).
        .section .vectors,"ax"
        .long   0
        .long   start
        .long   buserr
        .irp    n, 3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24
        .long   exc_\n
        .endr
        .rept   6                       | 25 to 30: the autovectors of levels 1 to 6
        .long   irq
        .endr
        .long   nmi                     | level 7, the interrupt switch: the patterns (M7, crt.S)
        .set    n, 32
        .rept   224
        .long   exc_stubs + (n - 32) * 8
        .set    n, n + 1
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

| exc_N: the vector number in %d0, then exception. Each stub is 8 bytes:
| move.w #N,%d0 (4) and bra.w exception (4).
        .irp    n, 3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,31
exc_\n: move.w  #\n,%d0
        bra.w   exception
        .endr
exc_stubs:
        .set    n, 32
        .rept   224
        move.w  #n,%d0
        bra.w   exception
        .set    n, n + 1
        .endr

| exception: an exception nobody expected; %d0.w the vector. The ROM stops,
| with "The ROM crashed (error N): please report it." on the summary row, and
| " at XXXX XXXX", the stacked PC, after N when SP is in the workspace's stack. It uses the M1 text
| routines, which need no stack, and keeps nothing.
        .globl  exception
| An exception during a probe, with SP in the stack, is expected, as a bus
| error is (buserr): the probe returns -1. The FPU's probe needs it: no FPU is
| an F-line exception (vector 11), not a bus error. The SP check keeps a crash
| in steps 1 to 3 a crash: .bss is not cleared yet then.
| docs/m5-rest/REST_DESIGN.md, section 4.
exception:
        cmpa.l  #STACK_LOW,%sp
        blo     1f
        cmpa.l  #STACK_TOP,%sp
        bhi     1f
        tst.b   probe_active
        beq     1f
        jmp     probe_fault
1:      move.w  #0x2700,%sr
        moveq   #0,%d3
        move.w  %d0,%d3                 | the vector
        moveq   #0,%d5                  | 1: the PC is known
        cmpa.l  #STACK_LOW,%sp
        blo     1f
        cmpa.l  #STACK_TOP-6,%sp
        bhi     1f
        move.l  2(%sp),%d4              | the stacked PC
        moveq   #1,%d5
1:      lea     TEXT0+32*ROWSTRIDE+2,CUR    | the summary row
        lea     s_blank,%a0
        CALL1   draw_text
        lea     TEXT0+32*ROWSTRIDE+2,CUR
        lea     s_stopped,%a0
        CALL1   draw_text
        move.l  %d3,%d1
        CALL1   draw_dec
        tst.l   %d5
        beq     2f
        lea     s_at,%a0
        CALL1   draw_text
        move.l  %d4,%d1
        CALL1   draw_addr
2:      lea     s_report,%a0
        CALL1   draw_text
        bra     halt

| irq: an interrupt at levels 1 to 6 (autovectors 25 to 30). It records the
| level and returns with the mask at 7: one interrupt per test window, and a
| line that stays asserted cannot hold the CPU. After the save of %d0 and %d1
| (8 bytes), the frame's SR is at 8(SP) and its vector word at 14(SP)
| (m68kcpu.h:1218-1228). docs/m2-vias/VIAS_DESIGN.md, section 5.1.
irq:    movem.l %d0/%d1,-(%sp)
        move.w  14(%sp),%d0
        and.w   #0x0FFF,%d0
        lsr.w   #2,%d0                  | the vector
        sub.w   #24,%d0                 | the level
        moveq   #0,%d1
        bset    %d0,%d1
        or.b    %d1,irq_levels
        addq.l  #1,irq_count
        or.w    #0x0700,8(%sp)
        movem.l (%sp)+,%d0/%d1
        rte

| buserr: a bus error. During a probe (crt.S), with SP in the stack, it is
| expected: the probe returns -1. Otherwise it is an exception.
buserr: cmpa.l  #STACK_LOW,%sp
        blo     1f
        cmpa.l  #STACK_TOP,%sp
        bhi     1f
        tst.b   probe_active
        beq     1f
        jmp     probe_fault
1:      move.w  #2,%d0
        bra     exception
