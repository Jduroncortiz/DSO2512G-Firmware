/* V10-R20: pure state logic of two stock routines, reconstructed from disassembly and compared with Unicorn runs of the stock code (tests/emu_diff_r20_zoomauto.py).
 * Neither is wired to hardware or to the key map in R20 (see docs/V10_R20_REPORT.md for the exact missing dependencies). No hardware access here.
 * (1) 0x8002239C  window-zoom key handler (key code 0x8D): toggles s[0x145], saves/zeroes the vertical positions s[0x78]/s[0xB8], derives the zoom timebase s[0x144] = s[0x14]-3.
 * (2) 0x80008430  AUTO timebase stage (two-state): state 0 = force trigger CH1/manual level and start a 200000-tick timer; state 1 = read FPGA counter (reg 0x14) and choose s[0x14]. */
#ifndef ZOOM_AUTO_H
#define ZOOM_AUTO_H
#include <stdint.h>
#define ZOOM_KEY 0x8Du
struct zoom_state { uint32_t saved_pos_a, saved_pos_b; uint32_t s18_mirror; uint32_t tb_idx; };   /* stock 0x8009E318+0x10, +0x14, +8 and +0xC (tb_idx is an input mirror of the timebase index) */
struct zoom_hooks { void (*refresh)(void *ctx, unsigned arg); void (*popup_limit)(void *ctx); void *ctx; };                  /* 0x8001D714(0xFF) and the "Limit" popup 0x80019C18 */
/* img = settings image (>= 0x160 bytes). Returns the stock r0 (0 = key consumed; the key code itself when the handler declines it; main loop stores it in s[0x12D]). */
uint32_t zoom_key(uint8_t *img, struct zoom_state *z, uint32_t key, const struct zoom_hooks *h);
struct auto_tb_state { uint8_t state, saved40, saved43; uint16_t saved48; };                                                 /* stock 0x8009E3A0+4, +9, +0xA, +0x12 */
struct auto_tb_hooks {
    void (*set_trigger)(void *ctx);                  /* 0x8000FC58 (settings already modified) */
    void (*sel_ch0)(void *ctx);                      /* 0x8000F238(0) */
    void (*timer_set)(void *ctx, uint32_t ticks);    /* 0x80003E0C(timer 0x801F1DEC, 0x30D40) */
    int  (*timer_expired)(void *ctx);                /* 0x80001960 */
    int  (*counter_read)(void *ctx, uint32_t *v);    /* 0x8000F3D8: FPGA reg 0x14; non-zero return = transfer failure (native addition: stock cannot fail) */
    void (*refresh)(void *ctx, unsigned arg);
    void *ctx;
};
/* Returns 1 when the stage completed (stock r0), 0 otherwise, <0 on a hook failure (stage state untouched, native addition). Timebase pick uses the 1-2-5 ladder (ns per division, 0x8002BBE8). */
int auto_tb_step(uint8_t *img, struct auto_tb_state *st, const struct auto_tb_hooks *h);
uint64_t zoom_auto_tb_ns(unsigned idx);              /* 1-2-5 ladder entry, 1 ns at idx 0 */
/* FW-DEV-01: zoom-window pan. EVIDENCE: the stock derivation 0x800070F8 consumes the signed 64-bit word s[0x148] ONLY in its zoom pass (s[0x150] != 0):
 * X1 = tb*6000 + s[0x20] - s[0x148] (picoseconds, same unit as s[0x28]) which sets the ring start s[0x30] (acq_derive.c); the stock zoom entry zeroes s[0x148]/s[0x14C];
 * the main-view indicator (stock 0x8002217C, app_view_zoom_window) reads it as a time offset of the window centre. The stock writer is the key handler at 0x800145B8 (logical key codes 6 and 8; the physical keys are UNRESOLVED): with zoom active it does
 * s[0x148] -= or += step, step = tbz*1000/10 ps (tbz*1000/25 while s[0x140]==1), clamped to +-(main-tbz)*6000 with a "Limit" message. This function reproduces step and clamp
 * (static read; not Unicorn-checked); the direction mapping of logical key to +-1 and the RUN-only restriction are native.
 * dir = +1: window moves to later time (indicator right), -1: earlier. main_tb_ns = main time/div (ns) saved at zoom entry.
 * Returns 0 (moved), ZOOM_PAN_LIMIT (already at the clamp, image untouched) or ZOOM_PAN_NA (zoom not active / geometry implausible, image untouched). */
#define ZOOM_PAN_LIMIT 1
#define ZOOM_PAN_NA   (-1)
int zoom_pan(uint8_t *img, uint64_t main_tb_ns, int dir);
#endif
