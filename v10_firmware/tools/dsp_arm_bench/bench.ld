ENTRY(bench_init)
SECTIONS { . = 0x80000000; .text : { *(.text .text.* .rodata .rodata.*) } .data : { *(.data .data.*) } .bss : { *(.bss .bss.* COMMON) } }
