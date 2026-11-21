/* rom.ld: one 256K image at 0x40000000. The last 4 bytes are the CRC-32,
   written by tools/crc.py stamp: the code may not reach them.
   See docs/m1-hello/HELLO_DESIGN.md, sections 3 and 8. */

OUTPUT_FORMAT("elf32-m68k")
OUTPUT_ARCH(m68k)
ENTRY(start)

MEMORY
{
    ROM (rx) : ORIGIN = 0x40000000, LENGTH = 256K - 4
}

SECTIONS
{
    .vectors 0x40000000 : { KEEP(*(.vectors)) } > ROM
    .text    0x40000400 : { *(.text) *(.text.*) } > ROM
    .rodata             : { *(.rodata) *(.rodata.*) } > ROM

    /* No workspace before M2: there must be nothing to put in RAM. */
    .data               : { *(.data) *(.data.*) } > ROM
    .bss                : { *(.bss) *(.bss.*) *(COMMON) } > ROM
    ASSERT(SIZEOF(.data) == 0 && SIZEOF(.bss) == 0, "no RAM before M2")

    /DISCARD/ : { *(.comment) *(.note*) }
}
