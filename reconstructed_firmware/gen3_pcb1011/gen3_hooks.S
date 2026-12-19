/* Entry trampolines placed at 0x81209000 (start of the extension). Each replaced call site is a single ARM `bl`. */
    .section .text.gen3_entry, "ax"
    .arm
    .global gen3_service_tramp
/* Replaces `bl 0x80019E7C` at 0x80015A74 (end of the main-loop body). The original callee may depend on r0-r3, so preserve and chain. */
gen3_service_tramp:
    push {r0-r3, r12, lr}
    bl   gen3_service
    pop  {r0-r3, r12, lr}
    ldr  pc, =orig_80019E7C                     /* tail-call original; lr already = 0x80015A78 */
    .ltorg

/* R8 non-modal CDC. (1) Replaces the TAIL branch `b 0x8001FD7C` at 0x80018D7C: remember where the stock USB screen would never return to, and the
 * settings flag the screen overwrites, then continue into the original screen function (its first instruction is `sub sp,sp,#8`; r0/r1/lr are dead there). */
    .global gen3_screen_enter
gen3_screen_enter:
    ldr  r0, =gen3_screen_lr
    str  lr, [r0]
    ldr  r1, =0x801B1FB8
    ldrb r1, [r1, #0x134]
    ldr  r0, =gen3_screen_f134
    strb r1, [r0]
    mov  r1, #1
    ldr  r0, =gen3_screen_valid
    strb r1, [r0]
    ldr  pc, =orig_usb_screen
    .ltorg
/* (2) Replaces the loop back-edge `b 0x8001FDF0` at 0x8001FE10. sp here = the stock screen function's sp (frame: sub sp,#8, nothing pushed). */
    .global gen3_screen_backedge
gen3_screen_backedge:
    bl   gen3_screen_exit_check
    cmp  r0, #0
    ldreq pc, =orig_usb_screen_loop
    mov  lr, r0
    add  sp, sp, #8
    bx   lr
    .ltorg
