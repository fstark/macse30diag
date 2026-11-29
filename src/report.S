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

| The columns inside the frame: the verdict, the name, what was found (M7,
| docs/m7-real/REAL_DESIGN.md 4, as diag.h).
#define COL_NAME        2
#define COL_FOUND       20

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

| A video RAM data line by its chip and pin, from LOOP bits 0-2 (the line,
| D24 + n): "UC7 pin 5 (D24)". Video RAM is an 8-bit port on D24-D31: UC7
| holds D24-D27, UC6 D28-D31, on pins 5, 6, 19, 20 (schematic redraw
| 050-0253-01, sheet "Video Interface" and its data-line matrix).
.macro VNAME
        lea     s_uc7,%a0
        move.l  LOOP,%d0
        and.l   #7,%d0
        cmp.l   #4,%d0
        blo     .Lchip\@
        lea     s_uc6,%a0
.Lchip\@:
        CALL1   draw_text
        move.l  LOOP,%d1
        and.l   #7,%d1
        lea     vram_pins,%a0
        move.b  (%a0,%d1.w),%d1
        and.l   #0xFF,%d1
        CALL1   draw_dec
        TEXT    s_open_d
        move.l  LOOP,%d1
        and.l   #7,%d1
        add.l   #24,%d1
        CALL1   draw_dec
        TEXT    s_close
.endm

| VR_ZERO and VR_ONE over the 8 data lines: the 68030 reads a long from the
| 8-bit video RAM as four bytes, so a bad line shows in each byte.
.macro FOLD reg
        move.l  \reg,%d0
        move.l  %d0,%d1
        swap    %d1
        or.w    %d1,%d0
        move.w  %d0,%d1
        lsr.w   #8,%d1
        or.b    %d1,%d0
        and.l   #0xFF,%d0
        move.l  %d0,\reg
.endm

| One kind of data line, for the lines n that match: kind 0 VR_ZERO only,
| 1 VR_ONE only, 2 both but not a line of the data pair.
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
        and.l   #7,%d1
        cmp.l   %d0,%d1
        beq     .Lskip\@
        move.l  VR_MISC,%d1
        lsr.l   #8,%d1
        and.l   #7,%d1
        cmp.l   %d0,%d1
        beq     .Lskip\@
        .endif
.Lcount\@:
        CALL1   newline
        TEXT    s_indent
        VNAME
        TEXT    s_colon
        TEXT    \suffix
.Lskip\@:
        addq.b  #1,LOOP
        cmp.b   #8,LOOP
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
        AT      1, 16                   | the interrupt button's hint (M7)
        TEXT    s_hint

        | The summary, row 32, only when video RAM failed: the report stops
        | here. Drawn while CRC_READ is still there. Otherwise C draws it.
        VRAM_FAULT
        beq     2f
        AT      32, 0
        lea     s_1_fault,%a0
        cmp.l   CRC_STORED,CRC_READ
        beq     1f
        lea     s_2_faults,%a0
1:      CALL1   draw_text
        TEXT    s_stops
2:

        | Step 1, row 3: if this shows, the code runs.
        AT      3, 0
        TEXT    s_ok
        COLUMN  COL_NAME
        TEXT    s_cpu
        COLUMN  COL_FOUND
        TEXT    s_running

        | Step 2, row 4: the verdict first.
        AT      4, 0
        lea     s_ok,%a0
        cmp.l   CRC_STORED,CRC_READ
        beq     1f
        lea     s_fail,%a0
1:      CALL1   draw_text
        COLUMN  COL_NAME
        TEXT    s_rom
        COLUMN  COL_FOUND
        move.l  CRC_READ,%d1
        CALL1   draw_hex
        cmp.l   CRC_STORED,CRC_READ
        beq     2f
        TEXT    s_expected
        move.l  CRC_STORED,%d1
        CALL1   draw_hex
2:
        | From here on, %d7 is LOOP.

        | Step 3, row 5, and its evidence lines: the verdict first.
        AT      5, 0
        lea     s_ok,%a0
        VRAM_FAULT
        beq     1f
        lea     s_fail,%a0
1:      CALL1   draw_text
        COLUMN  COL_NAME
        TEXT    s_vram
        COLUMN  COL_FOUND
        TEXT    s_64k
        VRAM_FAULT
        beq     c_entry                 | video RAM passed: the workspace, and C

        | The data lines, by chip and pin.
        FOLD    VR_ZERO
        FOLD    VR_ONE
        btst    #15,VR_MISC
        beq     1f
        CALL1   newline
        TEXT    s_indent
        move.l  VR_MISC,LOOP            | the pair: its lower line
        VNAME
        TEXT    s_and_mid
        move.l  VR_MISC,LOOP            | its upper line
        lsr.l   #8,LOOP
        VNAME
        TEXT    s_together
1:      moveq   #0,LOOP
        DATA_BITS 0, s_reads_0
        DATA_BITS 1, s_reads_1
        DATA_BITS 2, s_no_follow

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
        .globl  s_title, s_hint
s_title:        .asciz  "SE/30 DIAG 0.7"
s_hint:         .asciz  "Interrupt button: screen patterns"
s_cpu:          .asciz  "CPU and ROM"
s_running:      .asciz  "code is running"
s_rom:          .asciz  "ROM checksum"
s_expected:     .asciz  ", expected "
s_vram:         .asciz  "Video RAM"
s_64k:          .asciz  "64K in UC6, UC7"
s_ok:           .byte   0x0E, 0         | the check mark (tools/font.py)
s_fail:         .byte   0x0F, 0         | the cross
s_indent:       .asciz  "    "
s_uc7:          .asciz  "UC7 pin "
s_uc6:          .asciz  "UC6 pin "
s_open_d:       .asciz  " (D"
s_close:        .asciz  ")"
s_colon:        .asciz  ":"
vram_pins:      .byte   5, 6, 19, 20, 5, 6, 19, 20
s_and_mid:      .asciz  " and "
s_together:     .asciz  " move together"
s_reads_0:      .asciz  " reads 0 whatever is written"
s_reads_1:      .asciz  " reads 1 whatever is written"
s_no_follow:    .asciz  " does not follow writes"
s_and:          .asciz  "    and "
s_addr_lines:   .asciz  "    address lines "
s_addr_line:    .asciz  "    address line "
s_no_effect:    .asciz  " has no effect"
s_more_lines:   .asciz  " more address lines fail"
s_not_tested:   .asciz  "    cells not tested: a data or address line failed"
s_bad_cell:     .asciz  "    bad cell "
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
