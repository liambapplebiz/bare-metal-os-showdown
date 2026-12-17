ENTRY(_start)

SECTIONS
{
    . = 0x00100000;

    _kernel_start = .;

    .text : ALIGN(16) {
        *(.text.entry)
        *(.text .text.*)
    }

    .rodata : ALIGN(16) {
        *(.rodata .rodata.*)
    }

    .data : ALIGN(16) {
        *(.data .data.*)
    }

    .bss : ALIGN(16) {
        _bss_start = .;
        *(COMMON)
        *(.bss .bss.*)
        . = ALIGN(16);
        _bss_end = .;
    }

    . = ALIGN(4096);
    _kernel_end = .;

    /DISCARD/ : {
        *(.eh_frame)
        *(.comment)
        *(.note.*)
    }
}
