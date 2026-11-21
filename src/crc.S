| crc.S: step 2, the ROM checksum.
| See docs/m1-hello/HELLO_DESIGN.md, section 5.2.
|
| A CRC-32 as zlib computes it (reflected 0xEDB88320, start ~0, final ~), over
| the image but its last 4 bytes, through the table of build/crc_table.S.
| It reads at ROM_BASE, not through the overlay at 0, so a case's tap sees it.

#include "hw.inc"
#include "regs.inc"

        .text

| crc32, level 1: CRC_READ = the CRC of ROM_BASE .. ROM_BASE + CRC_OFFSET - 1.
| Uses %a0 pointer, %a2 table, %d0 crc, %d1 byte and index, %d2 count.
        .globl  crc32
crc32:
        lea     ROM_BASE,%a0
        lea     crc_table,%a2
        moveq   #-1,%d0
        move.l  #CRC_OFFSET,%d2
1:      moveq   #0,%d1
        move.b  (%a0)+,%d1
        eor.b   %d0,%d1                 | (crc ^ b) & 0xFF
        lsl.w   #2,%d1
        lsr.l   #8,%d0
        move.l  (%a2,%d1.w),%d1
        eor.l   %d1,%d0
        subq.l  #1,%d2
        bne     1b
        not.l   %d0
        move.l  %d0,CRC_READ
        RET1
