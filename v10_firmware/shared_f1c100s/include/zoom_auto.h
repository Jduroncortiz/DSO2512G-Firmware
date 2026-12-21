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
#endif
