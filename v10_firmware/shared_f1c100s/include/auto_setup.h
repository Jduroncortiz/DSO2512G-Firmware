/* V10-R22: decision logic of the stock AUTO setup: dispatcher 0x8000577C, vertical stages 0x80008568 (CH-A) / 0x80008F6C (CH-B), CH-B timebase stage 0x80008D90
 * (the CH-A timebase stage 0x80008430 is zoom_auto.c auto_tb_step, R20). Pure hook-based state logic, no hardware access; each decision is compared with Unicorn runs of the
 * stock code (tests/emu_diff_r22_auto.py). Non-blocking: every call advances at most one stage step; waiting = timer_expired() == 0 -> return 0.
 * Settings image (stock S = 0x801B1FB8): s[1] mode (4 = AUTO running), s[2] CH-B enable, s[0x14] timebase idx, s[0x40] trigger source, s[0x4A]/s[0x50] CH-A range idx/position,
 * s[0x8C]/s[0x94] CH-B range idx/position, s[0x131] menu flag, s[0x142] AUTO-hold flag. */
#ifndef AUTO_SETUP_H
#define AUTO_SETUP_H
#include <stdint.h>
#include "zoom_auto.h"
enum { AUTO_TMR_STAGE = 0, AUTO_TMR_SETTLE = 1, AUTO_TMR_TOTAL = 2, AUTO_TMR_MON = 3 };       /* stock 0x801F1DEC (also the hold timer), 0x801F1DF8, 0x801F1DE0, 0x801F1E04 */
enum { AUTO_KEY_START = 0x0A, AUTO_KEY_START_HOLD = 0x8A, AUTO_KEY_CANCEL = 0x0F };
enum { AUTO_TOTAL_UNITS = 0x7A1200u, AUTO_STAGE_UNITS = 0x186A0u, AUTO_SETTLE_INIT_UNITS = 0xC350u, AUTO_SETTLE_UNITS = 0x30D40u, AUTO_HOLD_UNITS = 0x1E8480u, AUTO_ITER_MAX = 10 };   /* units: us (3 timer ticks each) */
enum { AUTO_ST_VA = 0, AUTO_ST_VB = 1, AUTO_ST_TBA = 2, AUTO_ST_TBB = 3, AUTO_ST_FINISH = 4, AUTO_ST_HOLD = 5 };      /* stock sb[5] */
enum { AUTO_EV_NONE = 0, AUTO_EV_STARTED, AUTO_EV_DONE, AUTO_EV_TIMEOUT, AUTO_EV_CANCELLED };
struct auto_hooks {
    int  (*sel_ch)(void *ctx, unsigned ch);                         /* 0x8000F238; non-zero = failure */
    int  (*ext_read)(void *ctx, uint8_t *hi, uint8_t *lo);          /* 0x8000F378: FPGA reg 0x12, two bytes (hi = max, lo = min of the selected channel) */
    int  (*counter_read)(void *ctx, uint32_t *v);                   /* 0x8000F3D8: reg 0x14 */
    int  (*set_trigger)(void *ctx);                                 /* 0x8000FC58 (settings already modified) */
    void (*timer_set)(void *ctx, unsigned id, uint32_t units);      /* 0x80003E0C */
    int  (*timer_expired)(void *ctx, unsigned id);                  /* 0x80001960 */
    void (*refresh)(void *ctx, unsigned arg);                       /* 0x8001D714 */
    void (*rec_bytes)(void *ctx, unsigned ch, uint8_t *b4, uint8_t *b5);   /* display record bytes [4],[5] (stat max/min) of CH-A 0x801B25C0 / CH-B 0x801B2A76 */
    void (*event)(void *ctx, unsigned ev);                          /* popup 0x80019C18 / UI */
    void *ctx;
};
struct auto_sb {                                   /* AUTO working record 0x8009E3A0 */
    struct auto_tb_state tb;                       /* [4] state, [9],[0xA] saved s[0x40]/s[0x43]; saved48 = mid[] (caller) */
    uint8_t disp, vsub, flag[2], step[2], prev[2], iter, mon_sub;   /* [5] [6] [7],[8] [0xB],[0xC] [0xD],[0xE] [0xF] [0x10] */
    uint16_t mid[2];                               /* [0x12], [0x14] */
    uint8_t init_tb;                               /* stock byte 0x8009E30C: timebase index loaded into s[0x14] at AUTO start (caller-supplied) */
    uint8_t mon[4];                                /* [0..3] reg-0x12 bytes read by the monitor */
};
/* One vertical stage step (ch 0 = 0x80008568, ch 1 = 0x80008F6C). 1 = converged (stock r0), 0 = not yet, <0 hook failure (nothing modified before the failing hook). */
int auto_vertical_step(uint8_t *s, struct auto_sb *sb, unsigned ch, const struct auto_hooks *h);
int auto_tbb_step(uint8_t *s, struct auto_sb *sb, const struct auto_hooks *h);      /* CH-B timebase stage 0x80008D90 */
int auto_monitor_step(const uint8_t *s, struct auto_sb *sb, const struct auto_hooks *h);   /* always-on monitor of 0x8000577C (s[1] != 4, 0x801F1E04 expired) */
/* Dispatcher 0x8000577C after the monitor, key = stock key code. 0 = ok, <0 = hook failure. */
int auto_key(uint8_t *s, struct auto_sb *sb, uint32_t key, struct zoom_state *z, const struct auto_hooks *h);
/* Pure helpers (stock 0x8001C0C4 / 0x8001C134 entry bookkeeping, 0x80019D7C / 0x80019DEC position-derived words, 0x8000BF1C zoom exit). */
void auto_apply_pos(uint8_t *s, unsigned ch, int32_t pos, uint8_t b4, uint8_t b5);
void auto_entry_pos(uint8_t *s, unsigned ch, uint8_t b4, uint8_t b5, const struct auto_hooks *h);
int auto_zoom_exit(uint8_t *s, struct zoom_state *z, const struct auto_hooks *h);   /* 0x8000BF1C; <0: s[0x145] set but no zoom state supplied */
#endif
