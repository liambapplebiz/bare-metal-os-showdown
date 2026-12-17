OUTPUT_FORMAT(elf32-i386)
ENTRY(_start)
SECTIONS {
    . = 0x100000;
    .text : ALIGN(16) { KEEP(*(.start)) *(.text .text.*) }
    .rodata : ALIGN(64) { *(.rodata .rodata.*) }
    .data : ALIGN(64) { *(.data .data.*) }
    .bss (NOLOAD) : ALIGN(4096) {
        __bss = .;
        *(.bss .bss.* COMMON)
        . = ALIGN(4096);
        __end = .;
    }
    ASSERT(__end < 0x07000000, "static kernel exceeds the Luma memory budget")
    /DISCARD/ : { *(.comment .eh_frame .eh_frame.* .note.* .llvm_addrsig) }
}
