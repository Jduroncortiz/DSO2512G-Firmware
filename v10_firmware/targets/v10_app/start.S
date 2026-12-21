/* V10 application entry (R19). Entered by boot0 at 0x80000000 in SVC mode (S: stock entry runs the same mode sequence), MMU/caches state inherited (UNVERIFIED: stock itself
 * switches the MMU on late, so boot0 is assumed to leave it off). Order: mask IRQ/FIQ, per-mode stacks (as stock 0x80000000), SVC stack, watchdog restart (harmless if disabled),
 * BSS clear, main. No .data copy is needed: the image is loaded flat (VMA == LMA) and the linker asserts that .data is empty. Exceptions are parked by plat_exception (no watchdog feed). */
    .section .text.start, "ax"
    .arm
    .global _start
_start:
    msr  cpsr_c, #0xDB             /* UND */
    ldr  sp, =__stack_und
    msr  cpsr_c, #0xD7             /* ABT */
    ldr  sp, =__stack_abt
    msr  cpsr_c, #0xD2             /* IRQ */
    ldr  sp, =__stack_irq
    msr  cpsr_c, #0xD1             /* FIQ */
    ldr  sp, =__stack_fiq
    msr  cpsr_c, #0xD3             /* SVC, IRQ and FIQ masked: this firmware polls */
    ldr  sp, =__stack_top
    mrc  p15, 0, r0, c1, c0, 0     /* R20: clear SCTLR.V (low vectors), as the stock startup does (S) - our vectors live at address 0 */
    bic  r0, r0, #0x2000
    mcr  p15, 0, r0, c1, c0, 0
    ldr  r1, =0x01C20CB0           /* watchdog restart key (stock feed 0x800047F8) */
    ldr  r0, =0x14AF
    str  r0, [r1]
    ldr  r0, =__bss_start
    ldr  r1, =__bss_end
    mov  r2, #0
1:  cmp  r0, r1
    strlo r2, [r0], #4
    blo  1b
    bl   main
    ldr  r1, =startup_result       /* main returned: record its status and park (watchdog resets if armed) */
    str  r0, [r1]
2:  b    2b

    .macro VEC name, kind
    .global \name
\name:
    mov  r0, #\kind
    mov  r1, lr
    b    plat_exception
    .endm
    VEC vec_und, 1
    VEC vec_swi, 2
    VEC vec_pabt, 3
    VEC vec_dabt, 4
    VEC vec_res, 5
    VEC vec_irq, 6
    VEC vec_fiq, 7

    .section .bss.startup_result, "aw", %nobits
    .global startup_result
    .align 2
startup_result: .space 4
