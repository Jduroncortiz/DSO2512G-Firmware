/* V10 software timers and capture/trigger state machine (R12). Stock: 0x80003E0C timer_set, 0x80001960 timer_expired, 0x8001D95C now, 0x8001BFE4 signal-present
 * update, 0x8001B314 state machine. Clock: F1C100s timer 1, 24 MHz /8 = 3 MHz DOWN counter (init 0x8001D970: ctrl 0x34, reload 0xFFFFFFFF; current value at
 * 0x01C20C28); a timer object is {start, 3*units} with units = microseconds; expired when (start - now) (unsigned, wraps) >= 3*units, and the check RESTARTS the timer.
 * Verified differentially against the stock state machine executed in an ARM model (tests/emu_diff_r12_trig.py). NOT hardware validated.
 * Roll state 3 (s[0xED]==1, long timebases): float helpers identified in R12: 0x80023570 u32->f, 0x800232B8 fdiv, 0x800237CC rsub (b-a), 0x80023918 sub, 0x8002361C mul, 0x80023518 s64->f,
 * 0x800234E0 s32->f, 0x8002348C f->u32 (0 for <=0), 0x80023448 f->s32. ACQ_TRIG_ERR_ROLL is now only returned for values outside the verified ranges (float->int overflow). */
#ifndef ACQ_TRIG_H
#define ACQ_TRIG_H
#include <stdint.h>
#include "acq_ctrl.h"
#include "acq_settings.h"
#define ACQ_TRIG_ERR_ROLL (-50)
struct acq_timer { uint32_t start, ticks; };
void acq_timer_set(struct acq_timer *t, uint32_t now, uint32_t units_us);     /* 0x80003E0C */
int  acq_timer_expired(struct acq_timer *t, uint32_t now);                     /* 0x80001960 (restarts on expiry) */
enum acq_trig_ev { ACQ_EV_NONE = 0, ACQ_EV_ARMED = 1, ACQ_EV_TRIGGERED = 2, ACQ_EV_FORCED = 4, ACQ_EV_STOPPED = 8, ACQ_EV_ROLL = 16 };   /* ROLL: stock state 3 updated the window/position (roll step) */
struct acq_trig {
    struct acq_timer t_fill, t_roll, t_to, t_sig;   /* stock 0x801EA494, 0x801EA4A0, 0x801EA4AC, 0x801EA4B8 */
    uint8_t sig, toggle;                            /* RAM 0x8009E330 (signal present), 0x8009E331 (frame toggle written to reg2 bit7) */
    uint32_t prev_pos;                              /* RAM 0x8009E334: previous roll trigger position */
    uint32_t armed_count, trig_count;
};
void acq_trig_init(struct acq_trig *t);
/* One tick of 0x8001B314. img = settings image (updated like stock: s[0],s[0xE8],s[0xE9],s[0xEA],s[0xEC],s[0x13F],s[0x44]); set = view used for register
 * programming (re-derived from img on return); returns 0, FPGA_ERR_* or ACQ_TRIG_ERR_ROLL; *ev gets the events of this tick. */
int acq_trig_tick(struct acq_trig *t, uint8_t *img, struct acq_settings *set, uint32_t clk_w, const struct fpga_ops *o, struct acq_hw_shadow *sh, uint32_t now, unsigned *ev);
int acq_sel_ch(const struct fpga_ops *o, struct acq_hw_shadow *sh, unsigned ch);   /* R22: 0x8000F238 with an explicit channel argument (AUTO stages); shares the reg2 shadow with the capture machine */
#endif
