ENTRY(_start)
SECTIONS {
  . = 0x100000;
  __text_start = .;
  .text : { *(.text.start) *(.text .text.*) }
  . = ALIGN(4096);
  __text_end = .;
  .rodata : { *(.rodata .rodata.*) }
  . = ALIGN(4096);
  __rodata_end = .;
  .data : { *(.data .data.*) . = ALIGN(4096); }
  .bss : { __bss_start = .; *(.bss .bss.*) *(COMMON) . = ALIGN(4096); __bss_end = .; }
  __kernel_end = .;
  /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) *(.llvm_addrsig) }
}
