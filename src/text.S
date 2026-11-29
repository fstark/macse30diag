| text.S: drawing text on page 2, with no stack and no workspace.
| See docs/m1-hello/HELLO_DESIGN.md, section 4.
|
| Every routine takes CUR, the byte of the top line of a character cell, and
| leaves it after what it drew. Every routine destroys the scratch registers
| %d0 %d1 %d2 %a0 %a2. Drawing never reads video RAM.

#include "hw.inc"
#include "regs.inc"

        .text

| draw_char, level 2 (leaf): the glyph of code %d0.b at CUR; CUR += 1.
| A glyph is 10 bytes (M7). Destroys %d0 and %a2 only: the level-1 routines
| rely on it.
        .globl  draw_char
draw_char:
        lea     font,%a2
        and.l   #0x7F,%d0
        add.w   %d0,%d0                 | * 2
        adda.w  %d0,%a2
        lsl.w   #2,%d0                  | * 8
        adda.w  %d0,%a2                 | * 10 in all
        move.b  (%a2)+,(CUR)
        move.b  (%a2)+,1*LINE(CUR)
        move.b  (%a2)+,2*LINE(CUR)
        move.b  (%a2)+,3*LINE(CUR)
        move.b  (%a2)+,4*LINE(CUR)
        move.b  (%a2)+,5*LINE(CUR)
        move.b  (%a2)+,6*LINE(CUR)
        move.b  (%a2)+,7*LINE(CUR)
        move.b  (%a2)+,8*LINE(CUR)
        move.b  (%a2)+,9*LINE(CUR)
        addq.l  #1,CUR
        RET2

| draw_text, level 1: the NUL-ended string at %a0.
        .globl  draw_text
draw_text:
1:      move.b  (%a0)+,%d0
        beq     2f
        CALL2   draw_char
        bra     1b
2:      RET1

| draw_dec, level 1: %d1.w unsigned, in decimal, no leading zeros.
        .globl  draw_dec
draw_dec:
        and.l   #0xFFFF,%d1
        lea     pow10,%a0
1:      move.w  (%a0),%d2               | skip the powers above the value
        cmp.w   #1,%d2
        beq     2f
        cmp.w   %d2,%d1
        bhs     2f
        addq.l  #2,%a0
        bra     1b
2:      move.w  (%a0)+,%d2
        divu.w  %d2,%d1                 | quotient: the digit; remainder above
        moveq   #0x30,%d0
        add.b   %d1,%d0
        clr.w   %d1
        swap    %d1
        CALL2   draw_char
        cmp.w   #1,%d2
        bne     2b
        RET1

| draw_hex, level 1: %d1 as 8 hex digits.
        .globl  draw_hex
draw_hex:
        moveq   #7,%d2
1:      rol.l   #4,%d1
        moveq   #0x0F,%d0
        and.b   %d1,%d0
        add.b   #0x30,%d0
        cmp.b   #0x3A,%d0
        blo     2f
        addq.b  #7,%d0                  | A to F
2:      CALL2   draw_char
        dbra    %d2,1b
        RET1

| draw_addr, level 1: %d1 as XXXX XXXX.
        .globl  draw_addr
draw_addr:
        moveq   #7,%d2
1:      rol.l   #4,%d1
        moveq   #0x0F,%d0
        and.b   %d1,%d0
        add.b   #0x30,%d0
        cmp.b   #0x3A,%d0
        blo     2f
        addq.b  #7,%d0                  | A to F
2:      CALL2   draw_char
        cmp.w   #4,%d2
        bne     3f
        moveq   #0x20,%d0               | the space after 4 digits
        CALL2   draw_char
3:      dbra    %d2,1b
        RET1

| column, level 1: CUR to column %d0 inside the frame, on its row.
        .globl  column
column:
        move.l  CUR,%d1
        sub.l   #TEXT0,%d1
        divu.w  #ROWSTRIDE,%d1          | the row; at most 21 183 / 640
        and.l   #0xFFFF,%d1
        mulu.w  #ROWSTRIDE,%d1
        add.l   #TEXT0+2,%d1
        add.l   %d0,%d1
        move.l  %d1,CUR
        RET1

| newline, level 1: CUR to column 0 inside the frame, on the next row.
        .globl  newline
newline:
        lea     ROWSTRIDE(CUR),CUR
        moveq   #0,%d0
        bra     column

| clear, level 1: 0 (white) in all of page 2.
        .globl  clear
clear:
        lea     PAGE2,%a0
        moveq   #0,%d0
        move.w  #PAGE_SIZE/4-1,%d1
1:      move.l  %d0,(%a0)+
        dbra    %d1,1b
        RET1

| frame, level 1: the frame and its two rules; CUR at row 1, column 0 inside.
        .globl  frame
frame:
        lea     TEXT0,CUR
        lea     frame_rows,%a0
        moveq   #33,%d2
1:      move.b  (%a0)+,%d0              | left
        CALL2   draw_char
        moveq   #61,%d1
2:      move.b  (%a0),%d0               | fill
        CALL2   draw_char
        dbra    %d1,2b
        addq.l  #1,%a0
        move.b  (%a0)+,%d0              | right
        CALL2   draw_char
        lea     ROWSTRIDE-LINE(CUR),CUR
        dbra    %d2,1b
        lea     TEXT0+ROWSTRIDE+2,CUR
        RET1

        .section .rodata
pow10:  .word   10000, 1000, 100, 10, 1

| The frame, a row at a time: left, fill, right. Codes 1 to 9 are
| the box characters of tools/font.py: = | top-left top-right bottom-left
| bottom-right - and the two rule ends.
#define H2      1
#define V2      2
#define TL      3
#define TR      4
#define BL      5
#define BR      6
#define H1      7
#define RL      8
#define RR      9
frame_rows:
        .byte   TL, H2, TR              | row 0
        .byte   V2, 0x20, V2            | row 1: the title
        .byte   RL, H1, RR              | row 2
        .rept   28                      | rows 3 to 30: the tests, the RAM zone
        .byte   V2, 0x20, V2
        .endr
        .byte   RL, H1, RR              | row 31
        .byte   V2, 0x20, V2            | row 32: the summary
        .byte   BL, H2, BR              | row 33
