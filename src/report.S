| report.S: the strings and the M1 report.
| See docs/m1-hello/HELLO_DESIGN.md, section 6.
|
| report is level 0: start ends with bra report, and report ends in halt.
| It calls level-1 routines only, so the repeated lines are macros.

#include "hw.inc"
#include "regs.inc"

| CUR to row r, column c inside the frame.
.macro AT row, col
        lea     TEXT0+\row*ROWSTRIDE+2+\col,CUR
.endm

.macro TEXT label
        lea     \label,%a0
        CALL1   draw_text
.endm

.macro COLUMN col
        moveq   #\col,%d0
        CALL1   column
.endm

| The columns inside the frame: what was found, the verdict.
#define COL_FOUND       18
#define COL_OK          58
#define COL_FAIL        56

| Z clear when video RAM has a fault: a line, the data pair or a bad cell.
.macro VRAM_FAULT
        move.l  VR_ZERO,%d0
        or.l    VR_ONE,%d0
        or.l    VR_ADDR,%d0
        or.l    VR_MISC,%d0
.endm

| LOOP: bits 0-7 the bit or line number, bits 16-23 the lines of the group.
.macro LINES_TO reg
        move.l  LOOP,\reg
        swap    \reg
        and.l   #0xFF,\reg
.endm

| One kind of data bit line, for the bits n that match: kind 0 VR_ZERO only,
| 1 VR_ONE only, 2 both but not a bit of the data pair.
.macro DATA_BITS kind, suffix
        and.l   #0xFFFFFF00,LOOP
.Lnext\@:
        move.l  LOOP,%d0
        and.l   #0xFF,%d0
        .if \kind == 0
        btst    %d0,VR_ZERO
        beq     .Lskip\@
        btst    %d0,VR_ONE
        bne     .Lskip\@
        .elseif \kind == 1
        btst    %d0,VR_ONE
        beq     .Lskip\@
        btst    %d0,VR_ZERO
        bne     .Lskip\@
        .else
        btst    %d0,VR_ZERO
        beq     .Lskip\@
        btst    %d0,VR_ONE
        beq     .Lskip\@
        btst    #15,VR_MISC
        beq     .Lcount\@
        move.l  VR_MISC,%d1
        and.l   #0x1F,%d1
        cmp.l   %d0,%d1
        beq     .Lskip\@
        move.l  VR_MISC,%d1
        lsr.l   #8,%d1
        and.l   #0x1F,%d1
        cmp.l   %d0,%d1
        beq     .Lskip\@
        .endif
.Lcount\@:
        add.l   #0x10000,LOOP
        LINES_TO %d1
        cmp.l   #8,%d1
        bhi     .Lskip\@
        CALL1   newline
        TEXT    s_data_bit
        move.l  LOOP,%d1
        and.l   #0xFF,%d1
        CALL1   draw_dec
        TEXT    \suffix
.Lskip\@:
        addq.b  #1,LOOP
        cmp.b   #32,LOOP
        bne     .Lnext\@
.endm

| "  and K more ...", when more than 8 lines of the group matched.
.macro MORE suffix
        LINES_TO %d1
        cmp.l   #8,%d1
        bls     .Lnone\@
        CALL1   newline
        TEXT    s_and
        LINES_TO %d1
        subq.l  #8,%d1
        CALL1   draw_dec
        TEXT    \suffix
.Lnone\@:
.endm

| One bad cell line: its record in LOOP bits 0-15, the value read in \value.
.macro BAD_CELL value
        CALL1   newline
        TEXT    s_bad_cell
        move.l  LOOP,%d1
        and.l   #0x3FFF,%d1
        lsl.l   #2,%d1
        add.l   #VRAM,%d1
        CALL1   draw_addr
        TEXT    s_wrote
        move.l  LOOP,%d1
        and.l   #0xC000,%d1
        lsr.l   #8,%d1
        lsr.l   #4,%d1                  | t * 4
        lea     cell_patterns,%a0
        move.l  (%a0,%d1.w),%d1
        CALL1   draw_hex
        TEXT    s_read
        move.l  \value,%d1
        CALL1   draw_hex
.endm

        .text
        .globl  report
report:
        CALL1   clear
        CALL1   frame
        TEXT    s_title

        | The summary, row 40, only when video RAM failed: the report stops
        | here. Drawn while CRC_READ is still there. Otherwise C draws it.
        VRAM_FAULT
        beq     2f
        AT      40, 0
        lea     s_1_fault,%a0
        cmp.l   CRC_STORED,CRC_READ
        beq     1f
        lea     s_2_faults,%a0
1:      CALL1   draw_text
        TEXT    s_stops
2:

        | Step 1, row 3: if this shows, the code runs.
        AT      3, 0
        TEXT    s_cpu
        COLUMN  COL_FOUND
        TEXT    s_running
        COLUMN  COL_OK
        TEXT    s_ok

        | Step 2, row 4.
        AT      4, 0
        TEXT    s_rom
        COLUMN  COL_FOUND
        move.l  CRC_READ,%d1
        CALL1   draw_hex
        cmp.l   CRC_STORED,CRC_READ
        bne     1f
        COLUMN  COL_OK
        TEXT    s_ok
        bra     2f
1:      TEXT    s_expected
        move.l  CRC_STORED,%d1
        CALL1   draw_hex
        COLUMN  COL_FAIL
        TEXT    s_fail
2:
        | From here on, %d7 is LOOP.

        | Step 3, row 5, and its evidence lines.
        AT      5, 0
        TEXT    s_vram
        COLUMN  COL_FOUND
        TEXT    s_64k
        VRAM_FAULT
        bne     1f
        COLUMN  COL_OK
        TEXT    s_ok
        bra     c_entry                 | video RAM passed: the workspace, and C
1:      COLUMN  COL_FAIL
        TEXT    s_fail

        | The data lines.
        btst    #15,VR_MISC
        beq     1f
        CALL1   newline
        TEXT    s_data_bits
        move.l  VR_MISC,%d1
        and.l   #0x1F,%d1
        CALL1   draw_dec
        TEXT    s_and_mid
        move.l  VR_MISC,%d1
        lsr.l   #8,%d1
        and.l   #0x1F,%d1
        CALL1   draw_dec
        TEXT    s_together
1:      moveq   #0,LOOP
        DATA_BITS 0, s_reads_0
        DATA_BITS 1, s_reads_1
        DATA_BITS 2, s_no_follow
        MORE    s_more_bits

        | The address lines.
        btst    #31,VR_ADDR
        beq     1f
        CALL1   newline
        TEXT    s_addr_lines
        move.l  VR_ADDR,%d1
        swap    %d1
        and.l   #0xF,%d1
        CALL1   draw_dec
        TEXT    s_and_mid
        move.l  VR_ADDR,%d1
        swap    %d1
        lsr.l   #4,%d1
        and.l   #0xF,%d1
        CALL1   draw_dec
        TEXT    s_together
1:      moveq   #0,LOOP
2:      move.l  LOOP,%d0
        and.l   #0xFF,%d0
        btst    %d0,VR_ADDR
        beq     3f
        add.l   #0x10000,LOOP
        LINES_TO %d1
        cmp.l   #8,%d1
        bhi     3f
        CALL1   newline
        TEXT    s_addr_line
        move.l  LOOP,%d1
        and.l   #0xFF,%d1
        CALL1   draw_dec
        TEXT    s_no_effect
3:      addq.b  #1,LOOP
        cmp.b   #16,LOOP
        bne     2b
        MORE    s_more_lines

        | A line failed: the cells were not tested.
        move.l  VR_MISC,%d0
        and.l   #0x8000,%d0
        or.l    VR_ZERO,%d0
        or.l    VR_ONE,%d0
        or.l    VR_ADDR,%d0
        beq     1f
        CALL1   newline
        TEXT    s_not_tested
        bra     halt

        | The bad cells: the first 3, then how many more.
1:      move.l  VR_MISC,%d0
        swap    %d0
        tst.w   %d0
        beq     halt
        move.l  %usp,%a0
        move.l  %a0,LOOP
        BAD_CELL CELL1
        move.l  VR_MISC,%d0
        swap    %d0
        cmp.w   #2,%d0
        blo     halt
        move.l  %usp,%a0
        move.l  %a0,LOOP
        swap    LOOP
        BAD_CELL CELL2
        move.l  VR_MISC,%d0
        swap    %d0
        cmp.w   #3,%d0
        blo     halt
        movec   %msp,LOOP
        BAD_CELL CELL3
        move.l  VR_MISC,%d1
        swap    %d1
        and.l   #0xFFFF,%d1
        cmp.l   #3,%d1
        bls     halt
        CALL1   newline
        TEXT    s_and
        move.l  VR_MISC,%d1
        swap    %d1
        and.l   #0xFFFF,%d1
        subq.l  #3,%d1
        CALL1   draw_dec
        TEXT    s_more_cells
        bra     halt

        .section .rodata
s_title:        .asciz  "SE/30 DIAG 0.3"
s_cpu:          .asciz  "CPU and ROM"
s_running:      .asciz  "code is running"
s_rom:          .asciz  "ROM checksum"
s_expected:     .asciz  ", expected "
s_vram:         .asciz  "Video RAM"
s_64k:          .asciz  "64K"
s_ok:           .asciz  "OK"
s_fail:         .asciz  "FAIL"
s_data_bits:    .asciz  "  data bits "
s_data_bit:     .asciz  "  data bit "
s_and_mid:      .asciz  " and "
s_together:     .asciz  " move together"
s_reads_0:      .asciz  " reads 0 whatever is written"
s_reads_1:      .asciz  " reads 1 whatever is written"
s_no_follow:    .asciz  " does not follow writes"
s_and:          .asciz  "  and "
s_more_bits:    .asciz  " more data bits fail"
s_addr_lines:   .asciz  "  address lines "
s_addr_line:    .asciz  "  address line "
s_no_effect:    .asciz  " has no effect"
s_more_lines:   .asciz  " more address lines fail"
s_not_tested:   .asciz  "  cells not tested: a data or address line failed"
s_bad_cell:     .asciz  "  bad cell "
s_wrote:        .asciz  ": wrote "
s_read:         .asciz  ", read "
s_more_cells:   .asciz  " more bad cells"
s_1_fault:      .asciz  "1 fault."
s_2_faults:     .asciz  "2 faults."
s_stops:        .asciz  " The report stops here: later tests need video RAM."

| The exception handler of start.S.
        .globl  s_stopped, s_at, s_report, s_blank
s_stopped:      .asciz  "The ROM crashed (error "
s_at:           .asciz  " at "
s_report:       .asciz  "): please report it."
s_blank:        .asciz  "                                                            "
