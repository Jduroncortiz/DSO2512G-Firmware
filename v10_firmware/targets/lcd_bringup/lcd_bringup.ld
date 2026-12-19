ENTRY(_start)
MEMORY { RAM (rwx) : ORIGIN = 0x80000000, LENGTH = 0x40000 }   /* boot0 loads body at 0x80000000 (V); size cap here is ours */
SECTIONS {
  .text : { KEEP(*(.text.start)) *(.text .text.*) *(.rodata .rodata.*) } > RAM
  .data : { *(.data .data.*) } > RAM
  .bss (NOLOAD) : { __bss_start = .; *(.bss .bss.* COMMON) . = ALIGN(4); __bss_end = .; } > RAM
  __stack_top = ORIGIN(RAM) + LENGTH(RAM);
  __stack_bottom = __stack_top - 0x1000;
  ASSERT(__bss_end <= __stack_bottom, "bring-up image overlaps 4 KiB stack")
  ASSERT((__bss_start & 3) == 0 && (__bss_end & 3) == 0, "BSS word alignment")
  /DISCARD/ : { *(.comment) *(.ARM.attributes) }
}
