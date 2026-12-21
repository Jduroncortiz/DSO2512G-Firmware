/* V10-R19 shutdown lifecycle. Pure ordering logic; every action is a hook so the order and the refusal rules are host-testable. NOT run on hardware.
 * Stock evidence S: auto-off (0x80019E7C) = save settings, beep, delay, clear PE6; low battery (0x8001A070) = draw screen, delay, clear PE6. Native DEVIATIONS:
 * settings/calibration are NEVER written; the latch is released only after every earlier step reported success and only when the build wires a latch hook. */
#ifndef LIFECYCLE_H
#define LIFECYCLE_H
#include <stdint.h>
enum life_step { LS_GEN_OFF, LS_ACQ_STOP, LS_USB_OFF, LS_LCD_OFF, LS_WDOG_STOP, LS_LATCH, LS_COUNT };
enum life_state { LIFE_RUN, LIFE_DONE, LIFE_UNSUPPORTED, LIFE_FAULT };
enum life_reason { LR_NONE, LR_AUTO_OFF, LR_LOW_BATTERY, LR_MANUAL };
struct life_hooks {
    int (*act[LS_COUNT])(void *ctx);      /* 0 = success; NULL = step unsupported/not wired */
    void *ctx;
};
struct life {
    uint8_t state, reason, failed_step, done_mask;
    int last_err;
};
void life_init(struct life *l);
/* Runs the steps in enum order. Returns the resulting state. Rules: a NULL non-latch hook or a non-zero result stops the sequence (FAULT/UNSUPPORTED) and the latch is NOT released;
 * LR_MANUAL is always UNSUPPORTED (the power-key path is untraced, PE11 reader 0x800097BC); a NULL latch hook finishes with UNSUPPORTED after the safe steps (the unit stays powered). */
unsigned life_shutdown(struct life *l, const struct life_hooks *h, unsigned reason);
#endif
