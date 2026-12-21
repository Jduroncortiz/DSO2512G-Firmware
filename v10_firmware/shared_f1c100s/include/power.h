/* V10-R18 power/battery model. Evidence (S): LRADC data0 (0x01C2340C, 6 bit) sampled once per second by stock 0x80019E7C; bar/low-battery mapping 0x8001A044..0x8001A148 (Unicorn-checked);
 * auto power-off after 900 one-second ticks (0x384) when s[0x10B] != 0; PE6 (0x01C20890 port E, mask 0x40) is set high by 0x8001A17C at start and cleared by the stock power-off paths
 * (0x8001A0E4 low battery, 0x80019ED8 auto-off). I: activity (any key) resets the idle counter (stock reset site not traced). NOT physically validated.
 * The model only computes state. Releasing the latch is a board hook that is NOT wired in the R18 application. */
#ifndef POWER_H
#define POWER_H
#include <stdint.h>
#define POWER_LRADC_DATA0 0x01C2340Cu
#define POWER_LRADC_CTRL  0x01C23400u   /* stock init 0x80014BC0: ctrl = (ctrl & 0x00FFC082) | 0x02000261 (bit meanings not established here) */
#define POWER_AUTOOFF_S   900u
#define POWER_BAR_FULL    16u
#define POWER_WARMUP      2u
#define POWER_LOW_CONFIRM 3u
struct power_state {
    uint8_t raw, bar, low, valid;      /* bar 2..16 (stock state value), low = stock low-battery screen + power-off condition */
    uint8_t autooff_en;                /* s[0x10B] */
    uint32_t idle_s; uint8_t autooff_due, shutdown_req;
    uint8_t warm, lowcnt, low_conf;     /* R19: first POWER_WARMUP samples after init are ignored; a shutdown decision needs POWER_LOW_CONFIRM consecutive low samples (DEVIATION from stock, which acts at once) */
};
struct power_hooks { void (*release_latch)(void *ctx); void *ctx; };   /* NULL in R18 */
int  power_bar_from_raw(uint8_t raw6, uint8_t *bar);                   /* returns 1 when the stock path shows the low-battery screen (bar unchanged), else 0 and *bar */
void power_init(struct power_state *p, uint8_t autooff_en);
void power_tick(struct power_state *p, uint8_t raw6);                  /* once per second */
void power_activity(struct power_state *p);
#endif
