/* V10 native application lifecycle (R9). Hardware-independent logic, host-tested. NOT hardware validated.
 * Scope limits (honest): (1) no acquisition configuration source exists yet: stock loads settings from flash (U) and programs the timebase through
 * 0x8000FA28 (not reconstructed), so the app stays in APP_NO_CONFIG and issues NO capture-control writes until app_set_config() is given a
 * configuration; (2) no power-latch/shutdown (PE6 role unestablished), (3) front-panel keys are only sampled read-only (stock key semantics U).
 * Nothing here fabricates data: displayed samples are raw FPGA bytes of the last valid capture. */
#ifndef V10_APP_H
#define V10_APP_H
#include "dsp.h"
#include "fast_interp.h"
#include "norm_src.h"
#include "freq_cnt.h"
#include "saved_rec.h"
#include "pwrkey.h"
#include "acq_session.h"
#include "meas_acc.h"
#include "acq_settings.h"
#include "acq_derive.h"
#include "acq_trig.h"
#include "frontend.h"
#include "nvm_cal.h"
#include "wf.h"
#include "keypad.h"
#include "meas_time.h"
#include "meas_stock.h"
#include "gen.h"
#include "power.h"
#include "auto_setup.h"
#include "cursor.h"
#include "meas_if.h"
/* R15: stock measurement engines (0x80006AD4 / 0x800061AC / 0x800066C8) run on the captured sample buffer. valid: voltage engines ran (NOMINAL, calibration gain applied per stock, not physically validated);
 * tim: time results also computed (needs window geometry: G14 = 25000*n/window is INFERENCE, see R15 report). Stale after any settings change (compare wf_epoch). */
struct app_stock_meas { uint8_t valid, tim, interp, tb_off;   /* R23: tb_off: s[0x78]/s[0xB8] & 0x1808 == 0 -> top/base engine not run (stock worker 0x8001747C) */
      /* R23: interp=1 -> engines ran on the RESAMPLED 300-column buffer (stock ef==1 worker 0x800176B4), not on physical samples */
    struct meas_stock_out v; struct meas_stock_tb tb; struct meas_stock_fq fq; };
#define APP_ERR_LIMIT (-65)
/* R25 startup milestones (bit set = reached; sticky). Mirrored to UART2 (when it is up), the LCD (until the first capture) and #STATUS BOOT=. Evidence of progress only, not of correctness. */
enum { BOOT_ENTRY = 1u << 0, BOOT_CLOCK = 1u << 1, BOOT_MMU = 1u << 2, BOOT_MEM = 1u << 3, BOOT_LCD = 1u << 4, BOOT_FPGA_XPORT = 1u << 5, BOOT_FPGA_LINK = 1u << 6, BOOT_FE_READY = 1u << 7, BOOT_ACQ_READY = 1u << 8,
       BOOT_USB = 1u << 9, BOOT_LOOP = 1u << 10, BOOT_FAULT = 1u << 11, BOOT_USB_FAIL = 1u << 12, BOOT_NOR_FAIL = 1u << 13 };    /* R24: s[0xEF]==2 ("Limit", fewer than 15 samples per screen): stock display builder 0x800121F4 returns without building a record */
#define APP_ERR_ZOOMSRC (-64)   /* zoom second view needs the normal-sample source (0x8001C42C -> 0x8010720 non-fast branch), not reconstructed: refused, never substituted */
enum app_phase { APP_BOOT = 0, APP_NO_CONFIG, APP_RUN, APP_FAULT };
#define APP_BUF 3000u
struct app_raw_stats { int32_t vmin, vmax, sum; uint32_t n; uint8_t valid; uint64_t sumsq; };   /* raw offset-binary codes minus 128 (CH-A buffer); no volts (calibration U). sumsq = sum (code-128)^2 (scale 1, offset 0: NATIVE, not the stock scaled accumulation) */
/* R22 native AUTO setup (stock dispatcher 0x8000577C; see docs/V10_R22_REPORT.md). Local key only: no remote activation exists. */
enum app_auto_state { APP_AUTO_IDLE = 0, APP_AUTO_REQUESTED, APP_AUTO_RUNNING, APP_AUTO_DONE, APP_AUTO_NO_SIGNAL, APP_AUTO_CANCELLED, APP_AUTO_TIMEOUT, APP_AUTO_FAILED, APP_AUTO_REFUSED };
/* FW-DEV-03: math channel + FFT state. Controls are display-only (never written to the acquisition settings image). Results are computed from the RETAINED raw capture (rec.valid) under the update
 * policy in app_dsp_update(): once per new capture identity / parameter change, at most every DSP_MIN_FRAMES frames while captures stream, never from the display envelopes. */
#define DSP_MIN_FRAMES 8u
struct app_dsp {
    uint8_t math_en, math_op, math_scale, fft_en, fft_ch, fft_size, fft_win, fft_dc; int8_t math_pos;
    uint8_t dirty; uint32_t stamp_id, stamp_epoch, stamp_par, last_frame;
    int8_t math_status; int8_t math_tim; uint32_t math_id, math_n, math_runs, math_clip, math_div0, math_near, math_range; int64_t math_min, math_max;
    int8_t fft_status; uint32_t fft_runs, fft_vdiv_x; int32_t fft_vdiv_uv; struct dsp_fft_res fft;
};
struct app {
    struct acq_session ses;
    enum app_phase phase;
    int link_ok;            /* reg 0x11 readback equals the stock self-test word */
    uint32_t link_word;     /* last reg 0x11 readback (stock prints this value, 0x80015704) */
    int last_err;
    uint32_t frames, faults;
    struct app_raw_stats st;
    struct app_stock_meas sm[2]; uint32_t sm_epoch;
    uint8_t nsbuf[2][NS_MAX_COUNT]; uint8_t ns_valid; uint32_t boot_ms; sr_read_fn rec_rd; uint8_t rwork[SR_SLOT_LEN]; struct sr_rec rv; struct sr_index rix; uint8_t rv_valid; uint32_t rv_n, rv_slot; int rv_err;   /* R24 read-only saved-record viewer: never merged into live state */
    uint8_t fq_state; uint32_t fq_cnt, fq_gate, fq_polls; uint64_t fq_raw; struct wf_rec zwfa, zwfb; struct fi_work zfw; uint8_t zoom_valid, zoom_src; int zoom_err; uint32_t zoom_epoch, zoom_frames;   /* R23 zoom second view (stock builder 0x80022278, records 0x801B2F2C/0x801B33E2); src 1 envelope, 3 resampled */
    struct fi_work fw; struct fi_state fst; uint8_t fi_valid; int fi_err; uint32_t fi_epoch, fi_runs;   /* R23 fast-timebase (s[0xEF]==1): RESAMPLED display columns fw.outa/outb[0..299]; never raw samples */
    struct meas_nom nom; struct meas_td td; int td_err;   /* R14: NOMINAL (stock default scale, unvalidated) voltages and independent period/duty of the CH-A capture */
    struct app_dsp dsp; struct cur_state cur; uint32_t nav_gen; uint32_t ret_kept; uint8_t nav_stale;   /* FW-DEV-02: native cursors (display-space state only); nav_gen counts stopped-view navigations of the RETAINED capture (the capture itself is never replaced), nav_stale = measurements/snapshot describe the capture window, not the navigated view */
    uint8_t img[ACQ_SET_IMG];       /* settings image (R10): flash blob when valid, else stock default constants */
    struct acq_settings set;
    uint32_t clk_w;                 /* stock RAM word 0x8009E2FC (initial stock value 250,000,000) */
    struct acq_derive_ram ram;      /* stock RAM words 0x8009E2FC..0x8009E30C used by the derivation */
    struct acq_derive_notes notes;
    uint8_t img_from_flash, cfg_applied;
    uint8_t use_trig;               /* R12: settings loaded natively -> capture driven by the reconstructed trigger state machine (R9 caller-owned path: 0) */
    struct acq_trig trig;
    struct fe_state fe; uint8_t cal[FE_CAL_SIZE];   /* front-end shadow + calibration arrays (stock DEFAULTS only: flash calibration is not read) */
    const struct fe_pd *pd; uint32_t (*now)(void);  /* board hooks (PD data port, 3 MHz down counter); NULL -> acquisition stays gated */
    uint8_t fe_ready, fe_inited; uint32_t fe_gaps; int fe_err;
    uint32_t last_ev, roll_steps;
    struct auto_sb asb; struct zoom_state zst; struct acq_timer at[4]; uint8_t auto_st, auto_hold, auto_cancel, auto_dirty, auto_ev; int auto_err; uint32_t auto_runs;   /* R22 AUTO working record and software timers 0x801F1DEC/DF8/DE0/E04 */
    struct acq_timer t_disp, t_work; uint32_t roll_frames;   /* R21: stock main-loop timers 0x8009E864 (50 ms display pass) and 0x8009E870 (200 ms worker, checked inside the display pass) for the roll cycle */
    uint8_t nvm_set_state, nvm_cal_state; int nvm_err;
    /* R13 waveform: per-channel display records built ONLY from a valid acquisition (envelope read-out or sample-buffer decimation); wf_valid==0 -> nothing to draw */
    struct wf_rec wfa, wfb; uint8_t wf_valid, wf_src /* 0 none, 1 envelope (0x80011B34), 2 buffers (0x80007DF8) */; int wf_err; uint32_t wf_frames; uint8_t env0[600], env1[600];   /* R13: persistent-data provenance (enum app_nvm_set / nvm_cal_state) */
    /* R14: front-panel keys (stock scan/state machine reconstructed in keypad.c) and the independent control menu */
    struct kp kp; struct kp_hw khw; struct acq_timer ktimer; struct pk_state pk; struct acq_timer pktimer; uint32_t pk_short, pk_long; uint8_t pk_req;   /* R24: PE11 power-key machine (stock 0x8001A1E4), RECORDING ONLY: pk_req = stock long-press shutdown sequence WOULD start; never releases the latch */
     uint8_t kp_on, menu_item, popup; uint32_t b17_clear; uint32_t set_epoch, wf_epoch, key_events, key_last; int ctl_err;
    int cfg_reason;                 /* why the app is still in NO_CONFIG: 0 none, else acq_session/acq_timebase error */
    uint8_t bufA[APP_BUF], bufB[APP_BUF];
    struct power_state pw; uint32_t pw_t0; uint8_t (*bat_read)(void); uint8_t pw_run;   /* R18: battery model (read-only LRADC sample each second); latch release is NOT wired */
    struct gen_state gen; uint8_t gen_page, gen_cursor, gen_unit; uint32_t gen_ui; int gen_err;   /* R17: generator state (disabled at init); UI value in hundredths of unit, stock 0x80021584 */
    void (*on_capture)(void *ctx, struct app *a); void *on_capture_ctx;   /* R16: called once after every capture whose transfers all succeeded and whose display record + stock measurements were built (USB snapshot publisher); NULL = none */
};
/* R14 controls. Items of the INDEPENDENT (native, not the stock six-page) menu; navigation keys follow stock evidence (key 2 menu toggle = s[0x131], 0x10/0x11 item next/prev,
 * 6/8 value up/down, 9 exit). Every change is transactional: derive + validate, then commit; failure leaves the old settings untouched. */
enum app_ctl_item { CTL_RUNSTOP, CTL_TIMEBASE, CTL_CHMODE, CTL_A_RANGE, CTL_A_POS, CTL_A_COUPLING, CTL_B_RANGE, CTL_B_POS, CTL_B_COUPLING, CTL_SINGLE, CTL_CHSEL, CTL_TRIG_SRC, CTL_TRIG_MODE, CTL_TRIG_SLOPE, CTL_LEVEL_MODE, CTL_H_POS, CTL_A_PROBE, CTL_B_PROBE, CTL_ZPAN, CTL_CUR_VIS, CTL_CUR_SEL, CTL_CUR_MOVE, CTL_CUR_CH, CTL_MATH_EN, CTL_MATH_OP, CTL_MATH_SCALE, CTL_MATH_POS, CTL_FFT_EN, CTL_FFT_CH, CTL_FFT_SIZE, CTL_FFT_WIN, CTL_FFT_DC, CTL_COUNT };
int  app_ctl_adjust(struct app *a, unsigned item, int dir);     /* dir = +1 / -1; 0 on success, else error with settings unchanged */
int  app_gen_key(struct app *a, uint32_t ev);                  /* R17: generator page keys (stock 0x80021584 map); returns 1 when consumed */
void app_gen_reset(struct app *a);
void app_power_poll(struct app *a);                             /* R18: once-per-second battery/idle model update; never touches a GPIO */                              /* defaults, output disabled, no hardware access */
void app_key_event(struct app *a, uint32_t ev);                 /* decoded key event from kp_get_event */
void app_set_keys(struct app *a, const struct kp_hw *h);        /* enable key scanning (needs app_set_hw) */
#define APP_ERR_CTL_LIMIT (-61)
#define APP_ERR_AUTO_BUSY (-62)        /* R22: settings controls are refused while AUTO runs (stock earlier key handlers do not run in s[1]==4: inferred) */
#define APP_ERR_AUTO_NOT_READY (-63)   /* R22: AUTO refused: hardware not ready / no current valid capture / menu or zoom active */
int  app_auto_request(struct app *a, int hold);      /* physical key 0x0A (hold = 0) or long press 0x8A (hold = 1); asynchronous: progress in app_step */
void app_set_rec_reader(struct app *a, sr_read_fn rd);   /* R24: read-only flash reader for saved records (NULL = unavailable) */
int  app_rec_open(struct app *a, int n);                  /* loads record n for VIEWING only; live settings, captures and measurements are untouched */
void app_rec_close(struct app *a);
void app_freq_poll(struct app *a);                  /* R24: read-only counter read-out (regs 0x0F, 0x18, 0x19), once per capture while RUN (stock 0x8000F3F0 caller 0x80010198 requires s[0]==1) */
int  app_zoom_key(struct app *a);                   /* R23: stock zoom key 0x8D via the shared settings transaction (APP_ERR_GATED while AUTO runs / outside RUN) */
int  app_auto_cancel(struct app *a);                 /* stock cancel key 0x0F while AUTO runs */
void app_auto_service(struct app *a);                /* one bounded step; called from app_step */
#define APP_LINK_TEST_WORD 0x123456u   /* stock literal at 0x80015974, written to reg 0x11 at 0x800156F8 and read back at 0x80015700 */
int  app_init(struct app *a, const struct fpga_ops *o);        /* stock-established link self-test only (reg 0x11 write+readback); DEV: compares */
int  app_set_config(struct app *a, const struct acq_cfg *c, int64_t scale_d0);
/* R11: build the configuration exactly as stock does after boot: flash blob (valid marker) or stock default constants -> stock refresh chain
 * (derivation 0x800070F8 reconstructed natively, differentially verified) -> acq_cfg -> session. blob==NULL means "no valid flash blob" -> defaults.
 * The blob comes from a READ-ONLY flash read of 345 bytes at ACQ_SET_FLASH performed by the caller (no native flash driver yet). With stock defaults the
 * derived configuration is valid (cfg_reason==0) and the app enters RUN; a zero divisor or out-of-range index in the settings leaves it in NO_CONFIG. */
int  app_load_settings(struct app *a, const uint8_t *blob, uint32_t clk_w);
/* R12 readiness gate: the capture state machine does not start until the front end (shift chain, offset DACs, reg 0x1A) has been applied from the derived
 * settings with the stock-verified sequence. Elements not reconstructed are listed in fe_gaps; they are NOT replaced by assumptions. */
#define APP_ERR_GATED (-60)
#define APP_GAP_WORD_BITS   0x01u   /* shift-word bits 0-7,13-15,22,23 never driven (R14: owner = fe_state.word, keypad.c and frontend.c touch disjoint bits; R13: 0..7 = key-matrix drive of scan 0x80012698, left 0 after every scan (S); 13/22 cleared at init 0x800125A0 and driven only for s[1] in 6..9 by 0x800124E8 (refused natively); 17 has its own writer 0x80012678; 14, 15, 23 have NO writer in the image (initial RAM value assumed 0: I, not proven)) */
#define APP_GAP_SETTLE      0x02u   /* R14: key state machine 0x80012764 reconstructed; the analogue settling delay after relay changes (second timer 0x80182904, state machine 0x8001A1F0) is not */
#define APP_GAP_CALIB       0x04u   /* calibration arrays are stock DEFAULTS (offset 990000, gain 1000): flash record 0x2B1000 not read -> uncalibrated */
#define APP_GAP_SIGGEN      0x08u   /* regs 0x10/0x11, reg6 bit1/2: provisional signal-source interpretation (I); not written */
#define APP_GAP_CALVER      0x20u   /* R13: calibration record loaded from flash passed only the single stock range check (word 0x80 in 500..1500); no checksum exists: plausible, NOT verified */
#define APP_GAP_ROLL        0x10u   /* roll state machine (s[0xED]==1, stock state 3), the 50 ms display pass (envelope read-out, S for s[0xEF]==0&&s[0xF4]==0 which is the only roll-reachable case) and the 200 ms worker fetch (R21, plan Unicorn-equal) are reconstructed; NO hardware roll cycle has ever been observed, so FPGA ring behaviour, timing and raw-sample alignment in roll stay unvalidated */
/* R13: READ-ONLY persistent data (stock load order: calibration 0x8001AEE8 then settings 0x8001ADDC/0x80012EBC). rd = nor_ro_read-compatible reader (NULL -> gated).
 * Read failure (either record) -> app stays NO_CONFIG (gated, explicit error, nvm_err). Settings marker != 99 -> stock default constants AND stock default calibration
 * (stock does exactly this, then WRITES the defaults back to flash: that write is NOT performed here). Nothing is ever written to flash. */
enum app_nvm_set { APP_NVM_UNREAD = 0, APP_NVM_FLASH, APP_NVM_DEFAULT_MARKER, APP_NVM_READ_ERROR };
int  app_load_persistent(struct app *a, int (*rd)(uint32_t addr, uint8_t *buf, uint32_t len), uint32_t clk_w);
int  app_set_hw(struct app *a, const struct fe_pd *pd, uint32_t (*now)(void));
int  app_frontend_apply(struct app *a);                         /* fe_init (once) + reg 0x1A + CH-A (+ CH-B when s[2]==1), as stock 0x8000F9B0/0x80008BA0/0x800095FC */
/* FW-DEV-02 */
int  app_cursor_geom(const struct app *a, struct cur_geom *g);                     /* geometry of the DISPLAYED trace of cursor channel a->cur.ch: 0 ok, <0 not available */
int  app_meas_native(const struct app *a, unsigned ch, struct meas_res *r);        /* native measurements (meas_if.h) of the retained RAW capture; MIF_* error when unavailable */
int  app_set_mode(struct app *a, unsigned mode);                /* s[0]: 0 STOP, 1 RUN, 2 SINGLE; restarts acquisition like a settings change */
int  app_step(struct app *a);                                  /* one bounded scheduler tick: capture when RUN, no-op in NO_CONFIG/FAULT */
int  app_clear_fault(struct app *a);
/* FW-DEV-03: why stopped-view navigation is or is not available for the current display source (explicit, never silent). Only NAV_OK is implemented and evidence-backed (ring max/min read-out path, Unicorn-equal key handler). */
enum app_nav { NAV_OK = 0, NAV_LIVE, NAV_NODATA, NAV_STALE, NAV_RESAMPLED, NAV_NORMAL, NAV_ROLL, NAV_LIMIT };
int  app_nav_state(const struct app *a);
/* FW-DEV-03 math channels / FFT glue (app_dsp.c) */
int  app_dsp_ctl(struct app *a, unsigned item, int dir);                                   /* display-only control; 0 or APP_ERR_* */
void app_dsp_update(struct app *a);                                                         /* explicit update policy, called from app_step */
int  app_dsp_chan(const struct app *a, unsigned ch, struct dsp_chan *c);                    /* raw retained capture of channel ch with timing contract; 0 or a DM_ERR code */
int  app_math_sample(const struct app *a, uint32_t i, int64_t *v, unsigned *fl);            /* pointwise value in the unit of dsp.math_op */
int64_t app_math_per_div(const struct app *a);                                              /* units per division for the current op/scale */
const char *app_dsp_status_txt(int st);
int  app_math_ready(const struct app *a);                                                   /* 1 if dsp.math_status == DM_OK and the data belongs to the displayed capture */
#endif
