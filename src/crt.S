| crt.S: from assembly to C, and what C cannot write itself.
| See docs/m2-vias/VIAS_DESIGN.md, sections 4 and 5.1.
|
| C calls these with GCC's m68k ABI: arguments on the stack, the result in
| %d0; %d0 %d1 %a0 %a1 may be destroyed, every other register is kept.

#include "hw.inc"
#include "regs.inc"

        .text

| c_entry: video RAM passed (report.S). CRC_READ (%d7) is still the CRC read.
| The stack goes in page 1, the vectors stay the image's once the overlay is
| off (VBR), .bss is cleared, and main gets whether the ROM checksum failed
| and, from M7, the CRC read (to redraw row 4 after the patterns).
        .globl  c_entry
c_entry:
        lea     STACK_TOP,%sp
        move.l  #ROM_BASE,%d0
        movec   %d0,%vbr
        lea     _bss_start,%a0
        lea     _bss_end,%a2
        moveq   #0,%d0
1:      cmpa.l  %a2,%a0
        bhs     2f
        move.l  %d0,(%a0)+
        bra     1b
2:      move.l  CRC_READ,-(%sp)         | c_main(rom_fault, crc_read)
        moveq   #0,%d0
        cmp.l   CRC_STORED,CRC_READ
        beq     3f
        moveq   #1,%d0
3:      move.l  %d0,-(%sp)
        jsr     c_main
        bra     halt

| void text_at(int row, int col, const char *s): s on screen row row, column
| col inside the frame, through the M1 routine draw_text.
        .globl  text_at
text_at:
        movem.l %d2/%a2/%a5/%a6,-(%sp)
        move.l  20(%sp),%d0             | row
        mulu.w  #ROWSTRIDE,%d0
        add.l   24(%sp),%d0             | col
        add.l   #TEXT0+2,%d0
        move.l  %d0,CUR
        move.l  28(%sp),%a0
        CALL1   draw_text
        movem.l (%sp)+,%d2/%a2/%a5/%a6
        rts

| void screen_frame(void): page 2 cleared, the frame, the title and the
| interrupt button's hint, as report.S draws them (M7: the report back after
| the patterns, docs/m7-real/REAL_DESIGN.md 5.9).
        .globl  screen_frame
screen_frame:
        movem.l %d2/%a2/%a5/%a6,-(%sp)
        CALL1   clear
        CALL1   frame
        lea     s_title,%a0
        CALL1   draw_text
        lea     TEXT0+ROWSTRIDE+2+16,CUR
        lea     s_hint,%a0
        CALL1   draw_text
        movem.l (%sp)+,%d2/%a2/%a5/%a6
        rts

| nmi: the interrupt switch, level 7, autovector 31 (M7, design 4). With SP
| in the workspace's stack: one more press, nothing else changed; main.c
| and cells.c serve it between two tests (patterns.c). With no stack (steps
| 1 to 3, or the report stopped after a video RAM fault): halt, the screen
| as it is.
        .globl  nmi
nmi:    cmpa.l  #STACK_LOW,%sp
        blo     1f
        cmpa.l  #STACK_TOP,%sp
        bhi     1f
        addq.l  #1,presses
        rte
1:      bra     halt

| void set_ipl(int level): SR = supervisor, interrupt mask level.
        .globl  set_ipl
set_ipl:
        move.l  4(%sp),%d0
        and.w   #7,%d0
        lsl.w   #8,%d0
        or.w    #0x2000,%d0
        move.w  %d0,%sr
        rts

| void busy_loop(uint32_t n): n turns of the same two instructions, so that
| its time is fixed for the timers' clock check; n = 0 is taken as 1. The
| instruction cache is on during the loop: after the first turn it runs from
| the cache, at the 68030's own speed, not the ROM SIMM's.
        .globl  busy_loop
busy_loop:
        move.l  4(%sp),%d0
        bne     1f
        moveq   #1,%d0
1:      move.l  #0x0009,%d1             | CACR: clear and enable the instruction cache
        movec   %d1,%cacr
2:      subq.l  #1,%d0
        bne     2b
        move.l  #0x0008,%d1             | CACR: clear, cache off
        movec   %d1,%cacr
        rts

| void stop(void): the end of the report.
        .globl  stop
stop:   bra     halt

| The probes: one byte access that a bus error cannot stop. buserr (start.S)
| sees probe_active, puts SP back to probe_sp, and returns -1 from here.
| docs/m2-vias/VIAS_DESIGN.md, section 5.1.

| int probe_read8(const volatile uint8_t *p): the byte, or -1.
        .globl  probe_read8
probe_read8:
        move.l  4(%sp),%a0
        move.l  %sp,probe_sp
        st      probe_active
        moveq   #0,%d0
        move.b  (%a0),%d0
        sf      probe_active
        rts

| int probe_write8(volatile uint8_t *p, uint8_t v): 0, or -1. The nop waits
| for the write to end, so its bus error comes while probe_active is set.
        .globl  probe_write8
probe_write8:
        move.l  4(%sp),%a0
        move.l  8(%sp),%d1
        move.l  %sp,probe_sp
        st      probe_active
        move.b  %d1,(%a0)
        nop
        sf      probe_active
        moveq   #0,%d0
        rts

| int probe_read32(const volatile uint32_t *p, uint32_t *v): 0, or -1.
        .globl  probe_read32
probe_read32:
        move.l  4(%sp),%a0
        move.l  %sp,probe_sp
        st      probe_active
        move.l  (%a0),%d1
        sf      probe_active
        move.l  8(%sp),%a0
        move.l  %d1,(%a0)
        moveq   #0,%d0
        rts

| int probe_write32(volatile uint32_t *p, uint32_t v): 0, or -1.
        .globl  probe_write32
probe_write32:
        move.l  4(%sp),%a0
        move.l  8(%sp),%d1
        move.l  %sp,probe_sp
        st      probe_active
        move.l  %d1,(%a0)
        nop
        sf      probe_active
        moveq   #0,%d0
        rts

| int probe_call(void (*fn)(void *), void *arg): fn(arg) as one probe: 0, or
| -1 when a bus error or an exception came during it. probe_sp holds a return
| address into probe_call, so probe_fault's rts lands on the restoring code
| and the caller's registers come back either way. fn must call no probe_*:
| each sets probe_sp and clears probe_active.
| See docs/m6-passes/PASSES_DESIGN.md, section 4.
        .globl  probe_call
probe_call:
        movem.l %d2-%d7/%a2-%a6,-(%sp)
        move.l  48(%sp),%a0             | fn: after 11 registers and the return address
        move.l  52(%sp),%d0             | arg
        bsr     1f
        movem.l (%sp)+,%d2-%d7/%a2-%a6
        rts
1:      move.l  %sp,probe_sp
        st      probe_active
        move.l  %d0,-(%sp)
        jsr     (%a0)
        addq.l  #4,%sp
        sf      probe_active
        moveq   #0,%d0
        rts

| void icache(int on): the instruction cache on (cleared first) or off.
        .globl  icache
icache: moveq   #0x0008,%d0             | CACR: clear the cache, disabled
        tst.l   4(%sp)
        beq     1f
        moveq   #0x0009,%d0             | clear, enabled
1:      movec   %d0,%cacr
        rts

| probe_fault: from buserr, during a probe. The bus error frame is dropped.
        .globl  probe_fault
probe_fault:
        sf      probe_active
        move.l  probe_sp,%sp
        moveq   #-1,%d0
        rts

| The handlers' variables, in the workspace (cleared by c_entry).
        .bss
        .balign 4
        .globl  probe_sp, irq_count, probe_active, irq_levels, presses
probe_sp:       .space  4
irq_count:      .space  4
presses:        .space  4
probe_active:   .space  1
irq_levels:     .space  1
