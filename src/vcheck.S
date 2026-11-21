| vcheck.S: video RAM's data and address lines in the passes after the first,
| without wiping the screen: M1's checks (vram.S), at the same addresses,
| each value taken out before and put back after.
| See docs/m6-passes/PASSES_DESIGN.md, section 5.4.
|
| void vcheck(struct vcheck_result *r): zero at 0 and one at 1 (bit n: D24 + n
| read 0 when written 1, read 1 when written 0, folded over the four bytes
| of a long as M1's FOLD), lines_bad at 2 (a word, bit k: address line k has
| no effect).
|
| Between vcheck_body and vcheck_body_end no instruction reads memory but
| video RAM under test: bsr only writes the stack, and the helpers, which
| take values out and put them back, lie after vcheck_body_end with their
| rts. The bench limits a video RAM fault to that range (bench.lua in_code).
| Interrupts are masked throughout, and nothing between taking a value out
| and putting it back touches the workspace, which B = $FE000000 is part of.

#include "hw.inc"

#define P_BYTE  0xAA
#define Q_BYTE  0x55

        .text
        .globl  vcheck, vcheck_body, vcheck_body_end
vcheck:
        movem.l %d2-%d7/%a2-%a5,-(%sp)
        move.l  44(%sp),%a3             | r: after 10 registers and the return address
        move.w  %sr,%d7
        move.w  #0x2700,%sr
        lea     VRAM,%a2                | B
        moveq   #0,%d5                  | zero
        moveq   #0,%d6                  | one
        moveq   #0,%d3                  | the address lines
        bsr     save_data
vcheck_body:
        | The data lines: a walking 1 and a walking 0 at B, the opposite at
        | B+4. %d0 n, %d1 the value, %d2 the read.
        moveq   #0,%d0
1:      moveq   #0,%d1
        bset    %d0,%d1
        move.l  %d1,(%a2)
        not.l   %d1
        move.l  %d1,4(%a2)
        not.l   %d1
        move.l  (%a2),%d2
        and.l   %d1,%d2
        bne     2f
        or.l    %d1,%d5                 | read 0 when written 1
2:      not.l   %d1
        move.l  %d1,(%a2)
        not.l   %d1
        move.l  %d1,4(%a2)
        move.l  (%a2),%d2
        and.l   %d1,%d2
        beq     3f
        or.l    %d1,%d6                 | read 1 when written 0
3:      addq.b  #1,%d0
        cmp.b   #32,%d0
        bne     1b
        bsr     restore_data

        | Fold over the four bytes: a bad line shows in every byte. %d4: the
        | good bits, those of no data fault.
        move.l  %d5,%d0
        swap    %d0
        or.w    %d0,%d5
        move.w  %d5,%d0
        lsr.w   #8,%d0
        or.b    %d0,%d5
        move.l  %d6,%d0
        swap    %d0
        or.w    %d0,%d6
        move.w  %d6,%d0
        lsr.w   #8,%d0
        or.b    %d0,%d6
        move.b  %d5,%d4
        or.b    %d6,%d4
        not.b   %d4

        | The address lines, bytes at B and B + 2^k, both ways (vram.S:131-172).
        | %d0 k, %d1 2^k, %d2 the read, %a1 B + 2^k.
        moveq   #0,%d0
4:      moveq   #0,%d1
        bset    %d0,%d1
        lea     (%a2,%d1.l),%a1
        bsr     save_pair
        move.b  #P_BYTE,(%a1)
        move.b  #Q_BYTE,(%a2)
        move.b  (%a1),%d2
        eor.b   #P_BYTE,%d2
        and.b   %d4,%d2
        beq     5f
        bset    %d0,%d3                 | B + 2^k is B: line k stuck or open
5:      move.b  #P_BYTE,(%a2)
        move.b  #Q_BYTE,(%a1)
        move.b  (%a2),%d2
        eor.b   #P_BYTE,%d2
        and.b   %d4,%d2
        beq     6f
        bset    %d0,%d3                 | B is B + 2^k: line k stuck high
6:      bsr     restore_pair
        addq.b  #1,%d0
        cmp.b   #16,%d0
        bne     4b
vcheck_body_end:
        move.w  %d7,%sr
        move.b  %d5,(%a3)
        move.b  %d6,1(%a3)
        move.w  %d3,2(%a3)
        movem.l (%sp)+,%d2-%d7/%a2-%a5
        rts

| The helpers: the values out, into registers, and back. B + 4 and B + 2^k
| go back before B: when a line has no effect they are the same cell, and B's
| value is the one it held.
save_data:
        move.l  (%a2),%a4
        move.l  4(%a2),%a5
        rts
restore_data:
        move.l  %a5,4(%a2)
        move.l  %a4,(%a2)
        rts
save_pair:
        moveq   #0,%d2
        move.b  (%a2),%d2
        move.l  %d2,%a4
        move.b  (%a1),%d2
        move.l  %d2,%a5
        rts
restore_pair:
        move.l  %a5,%d2
        move.b  %d2,(%a1)
        move.l  %a4,%d2
        move.b  %d2,(%a2)
        rts
