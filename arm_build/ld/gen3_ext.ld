/* Generation III extension — placement justified in reconstructed_firmware/gen3_pcb1011/PLACEMENT_STATUS.md
 * Load: copied by a new scatter-table entry from the appended image area to 0x81209000 before the original zero-fill;
 * executes from there (SDRAM, 32 MB, write-through cacheable section, caches off at copy time). Heap base is moved to the end of the reserved region. */
MEMORY { EXT (rwx) : ORIGIN = 0x81209000, LENGTH = 0x8000 }  /* 32 KiB reserved (R7: was 16 KiB): [0x81209000,0x81211000). Heap base == 0x81211000 == end of this region. */
SECTIONS {
  .text   : { *(.text.gen3_entry) *(.text .text.*) } > EXT
  .rodata : { *(.rodata .rodata.*) . = ALIGN(4); } > EXT
  .data   : { *(.data .data.*) . = ALIGN(4); } > EXT
  __ext_image_end = .;                     /* end of bytes that must be present in the flash image */
  .bss (NOLOAD) : { . = ALIGN(16); __bss_start = .; *(.bss .bss.* COMMON) . = ALIGN(8); __bss_end = .; } > EXT
  __ext_end = .;
  __ext_reserved_end = ORIGIN(EXT) + LENGTH(EXT);
  ASSERT(__ext_end <= __ext_reserved_end, "extension (text+rodata+data+bss) exceeds reserved region")
  ASSERT(__ext_reserved_end == 0x81211000, "reserved end must equal the patched heap base")
  ASSERT(ORIGIN(EXT) >= 0x812088B0, "extension must start above the original ZI end")
  ASSERT(__bss_start >= __ext_image_end, "bss must not overlap loaded image")
  /DISCARD/ : { *(.comment) *(.ARM.attributes) *(.note.*) }
}
