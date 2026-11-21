| fpu.S: the FPU (UI5): its 32 data pins through FPIAR, the one register
| that holds all 32 bits (m68kfpu.cpp:2457), then a computation. GCC emits no
| FPU code in this build, so the test is here, assembled with -m68882.
| See docs/m5-rest/REST_DESIGN.md, section 5.6.
|
| int fpu_test(struct fpu_result *r): 0, or -1 when the FPU does not answer.
| The whole test runs as a probe (crt.S): a bus error or any exception, the
| F-line of a missing FPU first (exception, start.S), returns -1 through
| probe_fault, which puts SP back to probe_sp and returns. So nothing is
| pushed here, and only %d0 %d1 %a0 %a1 are used: the caller's registers stay
| intact either way.
|
| struct fpu_result: zero at 0, one at 4 (bits that read 0 / 1 whatever is
| written), product at 8 (3 x 7), pi10000 at 12.

        .text
        .globl  fpu_test
fpu_test:
        move.l  4(%sp),%a0              | r
        move.l  %sp,probe_sp
        st      probe_active
        fmove.l %d0,%fpiar              | does it answer
        fmove.l #0,%fpcr                | round to nearest, no exception enabled
        clr.l   (%a0)
        clr.l   4(%a0)
        movea.l #1,%a1                  | the bit
| Each value written to FPIAR, then the opposite to FPSR, which puts it on
| D0-D31 between the write and the read: an open pin then reads as the
| opposite, not as the value written (SPEC.md, the register walk). Not to an
| FP register: every arithmetic instruction, FMOVE to FPn among them, loads
| FPIAR with its own address (m68kfpu.cpp:1488; what FPIAR is for).
1:      move.l  %a1,%d0
        fmove.l %d0,%fpiar
        not.l   %d0
        fmove.l %d0,%fpsr
        fmove.l %fpiar,%d1
        move.l  %a1,%d0
        and.l   %d0,%d1
        bne     2f
        or.l    %d0,(%a0)               | written 1, read 0
2:      not.l   %d0
        fmove.l %d0,%fpiar
        not.l   %d0
        fmove.l %d0,%fpsr
        fmove.l %fpiar,%d1
        and.l   %d0,%d1
        beq     3f
        or.l    %d0,4(%a0)              | written 0, read 1
3:      add.l   %d0,%d0
        movea.l %d0,%a1                 | movea leaves the flags of add
        bne     1b
| The computation: 3 x 7, and pi (FMOVECR $00, the one offset used: an
| undefined one stops MAME, m68kfpu.cpp:1679-1681) x 10000, rounded.
        fmove.l #0,%fpsr                | the walk's values out of the status
        fmove.l #3,%fp0
        fmul.l  #7,%fp0
        fmove.l %fp0,8(%a0)
        fmovecr.x #0,%fp1
        fmul.l  #10000,%fp1
        fmove.l %fp1,12(%a0)
        sf      probe_active
        moveq   #0,%d0
        rts
