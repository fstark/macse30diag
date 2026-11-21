| vram.S: step 3, video RAM: the data lines, the address lines, every cell.
| See docs/m1-hello/HELLO_DESIGN.md, sections 5.3 to 5.5.
|
| B is VRAM. After each write that a read will check, the opposite value goes
| to B+4, so an open line cannot read back the value just written.

#include "hw.inc"
#include "regs.inc"

#define P_BYTE  0xAA
#define Q_BYTE  0x55

| \reg: k in, out the shift that puts the byte lane of B + 2^k at the top of a
| long: 24 - 8 * ((B + 2^k) & 3). Lane 1 for k = 0, lane 2 for k = 1, else 0.
.macro LANE_SHIFT reg
        tst.b   \reg
        bne     .Lk1\@
        moveq   #16,\reg
        bra     .Lend\@
.Lk1\@: cmp.b   #1,\reg
        bne     .Lk2\@
        moveq   #8,\reg
        bra     .Lend\@
.Lk2\@: moveq   #24,\reg
.Lend\@:
.endm

| %d2: a byte difference, zero-extended. Shift it to its lane by %d1 and keep
| only the good data bits: those in neither VR_ZERO nor VR_ONE. Sets Z.
.macro GOOD_ONLY
        lsl.l   %d1,%d2
        or.l    VR_ZERO,%d2
        eor.l   VR_ZERO,%d2
        or.l    VR_ONE,%d2
        eor.l   VR_ONE,%d2
.endm

        .text

| vram_lines, level 1: sets VR_ZERO, VR_ONE, VR_ADDR and VR_MISC bits 0-15.
| Scratch only: %d0 %d1 %d2 %a0 %a2.
        .globl  vram_lines
vram_lines:
        moveq   #0,VR_ZERO
        moveq   #0,VR_ONE
        moveq   #0,VR_ADDR
        moveq   #0,VR_MISC
        lea     VRAM,%a0

        | Data lines: a walking 1 and a walking 0. %d0 n, %d1 value, %d2 read.
        moveq   #0,%d0
1:      moveq   #0,%d1
        bset    %d0,%d1                 | 1 << n
        move.l  %d1,(%a0)
        not.l   %d1
        move.l  %d1,4(%a0)
        not.l   %d1
        move.l  (%a0),%d2
        and.l   %d1,%d2
        bne     2f
        or.l    %d1,VR_ZERO             | read 0 when written 1
2:      not.l   %d1                     | ~(1 << n)
        move.l  %d1,(%a0)
        not.l   %d1
        move.l  %d1,4(%a0)
        move.l  (%a0),%d2
        and.l   %d1,%d2
        beq     3f
        or.l    %d1,VR_ONE              | read 1 when written 0
3:      addq.b  #1,%d0
        cmp.b   #32,%d0
        bne     1b

        | The data pair: for each m in both, the n != m that m follows.
        | %d0 m, %d1 n, %d2 value then read, %a2 the n found (bits 0-7)
        | and how many (bits 8 up).
        moveq   #0,%d0
4:      btst    #15,VR_MISC
        bne     9f                      | a pair already
        btst    %d0,VR_ZERO
        beq     8f
        btst    %d0,VR_ONE
        beq     8f
        suba.l  %a2,%a2
        moveq   #0,%d1
5:      cmp.b   %d0,%d1
        beq     7f
        moveq   #0,%d2
        bset    %d1,%d2                 | write 1 << n: does m read 1?
        move.l  %d2,(%a0)
        not.l   %d2
        move.l  %d2,4(%a0)
        move.l  (%a0),%d2
        btst    %d0,%d2
        beq     7f
        moveq   #-1,%d2
        bclr    %d1,%d2                 | write ~(1 << n): does m read 0?
        move.l  %d2,(%a0)
        not.l   %d2
        move.l  %d2,4(%a0)
        move.l  (%a0),%d2
        btst    %d0,%d2
        bne     7f
        move.l  %a2,%d2                 | m follows n
        add.l   #0x100,%d2
        move.b  %d1,%d2
        move.l  %d2,%a2
7:      addq.b  #1,%d1
        cmp.b   #32,%d1
        bne     5b
        move.l  %a2,%d2
        lsr.l   #8,%d2
        cmp.l   #1,%d2
        bne     8f                      | not exactly one n
        move.l  %a2,%d2
        and.l   #0xFF,%d2               | n
        move.l  %d0,%d1
        and.l   #0xFF,%d1               | m
        cmp.l   %d1,%d2
        bhs     6f
        exg     %d1,%d2
6:      lsl.l   #8,%d2                  | %d1 min in bits 0-4, %d2 max in 8-12
        or.l    %d2,%d1
        or.l    #0x8000,%d1
        or.l    %d1,VR_MISC
8:      addq.b  #1,%d0
        cmp.b   #32,%d0
        bne     4b
9:

        | Address lines, bytes at B + 2^k: B+2^k is B (line k stuck low or open).
        | %d0 k, %d1 2^k then the lane shift, %d2 read, %a2 B + 2^k.
        moveq   #0,%d0
1:      moveq   #0,%d1
        bset    %d0,%d1
        lea     (%a0,%d1.l),%a2
        move.b  #P_BYTE,(%a2)
        addq.b  #1,%d0
        cmp.b   #16,%d0
        bne     1b
        move.b  #Q_BYTE,(%a0)
        moveq   #0,%d0
2:      moveq   #0,%d1
        bset    %d0,%d1
        lea     (%a0,%d1.l),%a2
        moveq   #0,%d2
        move.b  (%a2),%d2
        eor.b   #P_BYTE,%d2
        move.l  %d0,%d1
        LANE_SHIFT %d1
        GOOD_ONLY
        beq     3f
        bset    %d0,VR_ADDR
3:      addq.b  #1,%d0
        cmp.b   #16,%d0
        bne     2b

        | B is B + 2^j (line j stuck high).
        move.b  #P_BYTE,(%a0)
        moveq   #0,%d0
4:      moveq   #0,%d1
        bset    %d0,%d1
        lea     (%a0,%d1.l),%a2
        move.b  #Q_BYTE,(%a2)
        moveq   #0,%d2
        move.b  (%a0),%d2
        eor.b   #P_BYTE,%d2
        moveq   #24,%d1                 | B is on lane 0
        GOOD_ONLY
        beq     5f
        bset    %d0,VR_ADDR
5:      move.b  #P_BYTE,(%a2)
        addq.b  #1,%d0
        cmp.b   #16,%d0
        bne     4b

        | Two lines that move together, only when no line failed: a stuck line
        | makes every read look like a pair. %d0 j in bits 0-7, k in bits 8-15.
        tst.w   VR_ADDR
        bne     9f
        moveq   #0,%d0
6:      and.l   #0xFF,%d0               | k = 0
        moveq   #0,%d1
        bset    %d0,%d1
        lea     (%a0,%d1.l),%a2         | B + 2^j
        move.b  #Q_BYTE,(%a2)
7:      move.w  %d0,%d1
        lsr.w   #8,%d1                  | k
        cmp.b   %d0,%d1
        beq     8f
        btst    #31,VR_ADDR
        bne     8f                      | a pair already
        moveq   #0,%d2
        bset    %d1,%d2
        move.b  (%a0,%d2.l),%d2         | read B + 2^k
        and.l   #0xFF,%d2
        eor.b   #P_BYTE,%d2
        LANE_SHIFT %d1
        GOOD_ONLY
        beq     8f
        move.w  %d0,%d1                 | the pair: min in 16-19, max in 20-23
        lsr.w   #8,%d1
        and.l   #0xFF,%d1               | k
        move.l  %d0,%d2
        and.l   #0xFF,%d2               | j
        cmp.l   %d1,%d2
        bls     5f
        exg     %d1,%d2
5:      lsl.l   #4,%d1
        or.l    %d2,%d1
        swap    %d1
        bset    #31,%d1
        or.l    %d1,VR_ADDR
8:      add.w   #0x100,%d0
        move.w  %d0,%d1
        and.w   #0xFF00,%d1
        cmp.w   #0x1000,%d1
        bne     7b
        move.b  #P_BYTE,(%a2)
        addq.b  #1,%d0
        cmp.b   #16,%d0
        bne     6b
9:      RET1

| vram_cells, level 1: every long, 4 patterns, the opposite at its neighbour.
| Sets the count in VR_MISC bits 16-31, and the first 3 bad cells in
| CELL1..3, CELLS12 (USP) and CELLS3 (MSP): a record is the long index in
| bits 0-13 and the pattern index in bits 14-15.
| %d0 t, %d1 P, %d2 read, %a0 the cell, %a2 its neighbour.
        .globl  vram_cells
vram_cells:
        suba.l  %a0,%a0
        move.l  %a0,%usp
        moveq   #0,%d0
        movec   %d0,%msp
        lea     VRAM,%a0
1:      moveq   #0,%d0
2:      move.l  %d0,%d1
        lsl.w   #2,%d1
        lea     cell_patterns,%a2
        move.l  (%a2,%d1.w),%d1         | P
        move.l  %a0,%d2
        eor.w   #4,%d2
        move.l  %d2,%a2                 | B + (4i ^ 4)
        move.l  %d1,(%a0)
        not.l   %d1
        move.l  %d1,(%a2)
        not.l   %d1
        move.l  (%a0),%d2
        cmp.l   %d1,%d2
        bne     5f
        addq.b  #1,%d0
        cmp.b   #4,%d0
        bne     2b
3:      addq.l  #4,%a0
        cmpa.l  #VRAM+VRAM_SIZE,%a0
        bne     1b
        RET1

        | A bad cell: count it, and record it if it is one of the first 3.
5:      add.l   #0x10000,VR_MISC
        move.l  %a0,%d1
        sub.l   #VRAM,%d1
        lsr.l   #2,%d1                  | i
        ror.w   #2,%d0                  | t in bits 14-15
        or.w    %d0,%d1                 | the record, bits 0-15
        move.l  VR_MISC,%d0
        swap    %d0                     | the count
        cmp.w   #1,%d0
        bne     6f
        move.l  %d2,CELL1
        move.l  %usp,%a2
        move.l  %a2,%d0
        move.w  %d1,%d0
        move.l  %d0,%a2
        move.l  %a2,%usp
        bra     3b
6:      cmp.w   #2,%d0
        bne     7f
        move.l  %d2,CELL2
        move.l  %usp,%a2
        move.l  %a2,%d0
        swap    %d0
        move.w  %d1,%d0
        swap    %d0
        move.l  %d0,%a2
        move.l  %a2,%usp
        bra     3b
7:      cmp.w   #3,%d0
        bne     3b
        move.l  %d2,CELL3
        and.l   #0xFFFF,%d1
        movec   %d1,%msp
        bra     3b

        .section .rodata
        .balign 4
        .globl  cell_patterns
cell_patterns:
        .long   0x00000000, 0xFFFFFFFF, 0x55555555, 0xAAAAAAAA
