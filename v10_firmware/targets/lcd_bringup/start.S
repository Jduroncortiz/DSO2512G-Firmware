/* Minimal V10 entry. boot0 copies the body to 0x80000000 and jumps there (verified in boot0 analysis); it executes in SVC mode with
 * caches state left by boot0 (UNVERIFIED which). This file sets only its own stack and BSS; it does not touch MMU/caches/clocks. */
    .section .text.start, "ax"
    .arm
    .global _start
_start:
    msr  cpsr_c, #0xD3             /* SVC mode, IRQ and FIQ masked (boot0 enters in SVC; no interrupt handler is installed by this firmware) */
    ldr  sp, =__stack_top          /* private stack inside our own image area (nothing else runs in this firmware) */
    ldr  r0, =__bss_start
    ldr  r1, =__bss_end
    mov  r2, #0
1:  cmp  r0, r1
    strlo r2, [r0], #4
    blo  1b
    bl   main
    ldr  r1, =startup_result       /* main returned: record its status for a debugger and park */
    str  r0, [r1]
2:  b    2b                         /* main returns: park (no power-off implemented yet) */

    .section .bss.startup_result, "aw", %nobits
    .global startup_result
    .align 2
startup_result: .space 4
