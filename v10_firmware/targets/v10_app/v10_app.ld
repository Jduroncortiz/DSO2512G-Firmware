ENTRY(_start)
MEMORY { RAM (rwx) : ORIGIN = 0x80000000, LENGTH = 0x40000 }   /* boot0 loads the body at 0x80000000 (S); DRAM is 32 MiB (0x80000000..0x81FFFFFF, S), our image region is limited to 256 KiB by choice */
SECTIONS {
  .text : { KEEP(*(.text.start)) *(.text .text.*) *(.rodata .rodata.*) } > RAM
  .data : { *(.data .data.*) } > RAM
  .bss (NOLOAD) : { __bss_start = .; *(.bss .bss.* COMMON) . = ALIGN(4); __bss_end = .; } > RAM
  .ttb (NOLOAD) : ALIGN(0x4000) { __ttb = .; . += 0x4000; } > RAM    /* R19: 16 KiB L1 translation table, 16 KiB aligned (stock uses 0x800A0000) */
  __image_end = .;
  __stack_top = ORIGIN(RAM) + LENGTH(RAM);                       /* SVC stack 4 KiB */
  __stack_bottom = __stack_top - 0x1000;
  __stack_fiq = __stack_bottom; __stack_irq = __stack_fiq - 0x100; __stack_abt = __stack_irq - 0x100; __stack_und = __stack_abt - 0x100; __exc_stacks_low = __stack_und - 0x100;
  ASSERT(__image_end <= __exc_stacks_low, "image (text+bss+ttb) overlaps the exception/SVC stacks")
  ASSERT(SIZEOF(.data) == 0, ".data must be empty: the flat image has no data copy step")
  ASSERT((__bss_start & 3) == 0 && (__bss_end & 3) == 0, "BSS word alignment")
  ASSERT((__ttb & 0x3FFF) == 0, "translation table alignment")
  ASSERT(__image_end <= 0x80000000 + 0x2000000, "image beyond 32 MiB DRAM")
  /DISCARD/ : { *(.comment) *(.ARM.attributes) }
}
