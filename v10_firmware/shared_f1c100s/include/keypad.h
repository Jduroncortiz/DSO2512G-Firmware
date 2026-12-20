/* V10 front-panel key scanning (R14). Stock evidence (S, differentially verified in the ARM model, tests/emu_diff_r14_key.py):
 *  - keys are scanned through the SAME shared 24-bit shift word as the analogue front end (RAM 0x8009E2D8+8, PD17 data / PD18 latch / PD19 clock);
 *    the low byte (bits 0..7) is the column drive: scan step i (i=0..7) drives bits = 0xFF with bit i low (walking zero), then shifts the word out
 *    (0x80012934), waits 10 (units of 0x8000A908), and samples PD11 (0x800) then PD12 (0x1000) at 0x01C2087C; the byte is restored to 0 and shifted out again after the scan;
 *  - key code = 8*(row-1) + (step+2) with row 1 = PD11, row 2 = PD12  (codes 2..17; 0 = no key); PE11 (0x01C208A0 bit 0x800) is a modifier that adds 0x40 to the event;
 *  - state machine 0x80012764, run when the 15 ms-class timer 0x801828F8 (period 0x3A98 units) expires: state 0 idle/scan, 1 held (counter [2]; release -> event on release;
 *    counter > 0x32 -> long press, event|0x80), 2 post-release (3 ticks), 3 wait-release; in the settings state s[1]==1 with s[0x131]==0 the keys 6, 8, 0x10, 0x11 auto-repeat (event every tick);
 *  - event byte 0x8009E2D8[5] is consumed by 0x80010DD0 (swallowed once if s[0x142] != 0).
 * Beeper (0x80005F00) and delays are injected hooks. Interpretation of the codes (which physical button) is NOT in this module. NOT hardware validated. */
#ifndef KEYPAD_H
#define KEYPAD_H
#include <stdint.h>
#include "frontend.h"
struct kp_hw {
    uint32_t (*pe_rd)(void *);          /* 0x01C208A0 */
    void     (*delay)(void *, uint32_t);/* 0x8000A908 */
    void     (*beep)(void *, uint32_t); /* 0x80005F00 */
    void *ctx;
};
struct kp { uint8_t st, key, cnt, st2, b4, ev, f6; uint32_t cnt_c, z2cc; };   /* RAM 0x8009E2D8 +0,1,2,3,4,5,6, +0xC, 0x8009E2CC */
#define KP_EV_LONG 0x80u
#define KP_EV_PE   0x40u
void     kp_init(struct kp *k);
uint32_t kp_any(const struct fe_pd *p);                                   /* 0x8000979C: 0 / 1 (PD11) / 2 (PD12) */
uint32_t kp_scan(struct fe_state *f, const struct fe_pd *p, const struct kp_hw *h);   /* 0x80012698: key code or 0; word bits 0..7 left 0, word shifted out */
void     kp_step(struct kp *k, struct fe_state *f, const struct fe_pd *p, const struct kp_hw *h, uint8_t *img, int timer_expired);   /* 0x80012764 */
uint32_t kp_get_event(struct kp *k, uint8_t *img);                        /* 0x80010DD0 */
#endif
