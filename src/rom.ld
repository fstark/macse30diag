/* rom.ld: one 256K image at 0x40000000. The last 4 bytes are the CRC-32,
   written by tools/crc.py stamp: the code may not reach them.
   From M2, the workspace: .bss in page 1 of video RAM, below the stack.
   See docs/m1-hello/HELLO_DESIGN.md, section 8, and
   docs/m2-vias/VIAS_DESIGN.md, sections 3 and 8. */

OUTPUT_FORMAT("elf32-m68k")
OUTPUT_ARCH(m68k)
ENTRY(start)

MEMORY
{
    ROM (rx) : ORIGIN = 0x40000000, LENGTH = 256K - 4
    WS  (rw) : ORIGIN = 0xFE000000, LENGTH = 0x7000
}

SECTIONS
{
    .vectors 0x40000000 : { KEEP(*(.vectors)) } > ROM
    .text    0x40000400 : { *(.text) *(.text.*) } > ROM
    .rodata             : { *(.rodata) *(.rodata.*) } > ROM

    /* Nothing is copied to RAM: C has no initialised writable variable. */
    .data               : { *(.data) *(.data.*) } > ROM
    ASSERT(SIZEOF(.data) == 0, "no .data: make it const, or start it at 0")

    /* Cleared by c_entry. The stack is the 4K above WS. */
    .bss (NOLOAD) : ALIGN(4) {
        _bss_start = .;
        *(.bss) *(.bss.*) *(COMMON)
        . = ALIGN(4);
        _bss_end = .;
    } > WS
    ASSERT(_bss_end <= 0xFE007000, "the workspace runs into the stack")

    /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) }
}
