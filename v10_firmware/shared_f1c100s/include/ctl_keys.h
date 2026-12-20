/* V10-R15: main-scope key handler 0x80013520 (RUN/STOP 0xF, SINGLE 3, key 9, channel select 5, long-5 = 0x85) and the PE11 quick-toggle handler 0x8001C48C
 * (trigger source/mode/slope/level-mode, coupling, probe), reconstructed on the settings image. Pure functions: no hardware access. */
#ifndef CTL_KEYS_H
#define CTL_KEYS_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define CTL_POPUP_CH1 1
#define CTL_POPUP_CH2 2
struct ctl_hooks {
    void (*derive)(void *ctx);                 /* stock 0x800070F8 (settings derivation); native: marks the image for acq_settings_refresh */
    void (*set_b17)(void *ctx, int v);         /* stock 0x80012678 (shift-word bit 17); native: recorded, front end re-applied by the readiness gate */
    void (*popup)(void *ctx, int which);       /* stock 0x80019C18 label (CH1/CH2) */
    void *ctx;
};
/* 0x80013520: img = settings image (>= 0x158 bytes). Equivalent to the stock handler on the image; hooks record the calls. */
void ctl_main_key(uint8_t *img, uint32_t key, const struct ctl_hooks *h);
/* Stock volts/position limit 0x80010534 (micro-volts): 800000 / (100000 / v) for v < 100000, else 800000 * (v / 100000). */
int64_t ctl_pos_limit_uv(int32_t vdiv_uv);
#ifdef __cplusplus
}
#endif
#endif
