/* V10 native application lifecycle (R9). Hardware-independent logic, host-tested. NOT hardware validated.
 * Scope limits (honest): (1) no acquisition configuration source exists yet: stock loads settings from flash (U) and programs the timebase through
 * 0x8000FA28 (not reconstructed), so the app stays in APP_NO_CONFIG and issues NO capture-control writes until app_set_config() is given a
 * configuration; (2) no power-latch/shutdown (PE6 role unestablished), (3) front-panel keys are only sampled read-only (stock key semantics U).
 * Nothing here fabricates data: displayed samples are raw FPGA bytes of the last valid capture. */
#ifndef V10_APP_H
#define V10_APP_H
#include "acq_session.h"
#include "meas_acc.h"
enum app_phase { APP_BOOT = 0, APP_NO_CONFIG, APP_RUN, APP_FAULT };
#define APP_BUF 3000u
struct app_raw_stats { int32_t vmin, vmax, sum; uint32_t n; uint8_t valid; };   /* raw offset-binary codes minus 128; no volts (calibration U) */
struct app {
    struct acq_session ses;
    enum app_phase phase;
    int link_ok;            /* reg 0x11 readback equals the stock self-test word */
    uint32_t link_word;     /* last reg 0x11 readback (stock prints this value, 0x80015704) */
    int last_err;
    uint32_t frames, faults;
    struct app_raw_stats st;
    uint8_t bufA[APP_BUF], bufB[APP_BUF];
};
#define APP_LINK_TEST_WORD 0x123456u   /* stock literal at 0x80015974, written to reg 0x11 at 0x800156F8 and read back at 0x80015700 */
int  app_init(struct app *a, const struct fpga_ops *o);        /* stock-established link self-test only (reg 0x11 write+readback); DEV: compares */
int  app_set_config(struct app *a, const struct acq_cfg *c, int64_t scale_d0);
int  app_step(struct app *a);                                  /* one bounded scheduler tick: capture when RUN, no-op in NO_CONFIG/FAULT */
int  app_clear_fault(struct app *a);
#endif
