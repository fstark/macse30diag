| report.S: the strings and the M1 report.
| See docs/m1-hello/HELLO_DESIGN.md, section 6.
|
| report is level 0: start ends with bra report, and report ends in halt.

#include "hw.inc"
#include "regs.inc"

| CUR to row r, column c inside the frame.
.macro AT row, col
        lea     TEXT0+\row*ROWSTRIDE+2+\col,CUR
.endm

| The columns inside the frame: the name, what was found, the verdict.
#define COL_FOUND       18
#define COL_OK          58
#define COL_FAIL        56

        .text
        .globl  report
report:
        CALL1   clear
        CALL1   frame
        lea     s_title,%a0
        CALL1   draw_text

        | The summary, row 40.
        AT      40, 0
        lea     s_no_fault,%a0
        cmp.l   CRC_STORED,CRC_READ
        beq     1f
        lea     s_1_fault,%a0
1:      CALL1   draw_text
        lea     s_no_more,%a0
        CALL1   draw_text

        | Step 1, row 3: if this shows, the code runs.
        AT      3, 0
        lea     s_cpu,%a0
        CALL1   draw_text
        moveq   #COL_FOUND,%d0
        CALL1   column
        lea     s_running,%a0
        CALL1   draw_text
        moveq   #COL_OK,%d0
        CALL1   column
        lea     s_ok,%a0
        CALL1   draw_text

        | Step 2, row 4: the CRC read, and the one stored when they differ.
        AT      4, 0
        lea     s_rom,%a0
        CALL1   draw_text
        moveq   #COL_FOUND,%d0
        CALL1   column
        move.l  CRC_READ,%d1
        CALL1   draw_hex
        cmp.l   CRC_STORED,CRC_READ
        bne     1f
        moveq   #COL_OK,%d0
        CALL1   column
        lea     s_ok,%a0
        CALL1   draw_text
        bra     halt
1:      lea     s_expected,%a0
        CALL1   draw_text
        move.l  CRC_STORED,%d1
        CALL1   draw_hex
        moveq   #COL_FAIL,%d0
        CALL1   column
        lea     s_fail,%a0
        CALL1   draw_text
        bra     halt

        .section .rodata
s_title:        .asciz  "SE/30 DIAG 0.1"
s_cpu:          .asciz  "CPU and ROM"
s_running:      .asciz  "code is running"
s_rom:          .asciz  "ROM checksum"
s_expected:     .asciz  ", expected "
s_ok:           .asciz  "OK"
s_fail:         .asciz  "FAIL"
s_no_fault:     .asciz  "No fault."
s_1_fault:      .asciz  "1 fault."
s_no_more:      .asciz  " Nothing more is tested in this version."
