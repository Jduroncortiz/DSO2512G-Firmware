/* Minimal V10 entry. boot0 copies the body to 0x80000000 and jumps there (verified in boot0 analysis); it executes in SVC mode with
 * caches state left by boot0 (UNVERIFIED which). This file sets only its own stack and BSS; it does not touch MMU/caches/clocks. */
    .section .text.start, "ax"
    .arm
    .global _start
_start:
    ldr  sp, =__stack_top          /* private stack inside our own image area (nothing else runs in this firmware) */
    ldr  r0, =__bss_start
    ldr  r1, =__bss_end
    mov  r2, #0
1:  cmp  r0, r1
    strlo r2, [r0], #4
    blo  1b
    bl   main
2:  b    2b                         /* main returns: park (no power-off implemented yet) */
