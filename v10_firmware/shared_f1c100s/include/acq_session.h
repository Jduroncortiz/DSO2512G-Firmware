/* V10 native acquisition session: composes the reconstructed stock pieces (acq_ctrl, acq_plan, fpga_sample) into a bounded capture cycle.
 * Evidence: the individual pieces are S/R. The ORDER setup_capture -> wait status bit1 -> read is S for the max/min reader 0x80011B34 only;
 * for the main sample path the stock worker 0x8001747C issues no wait (docs/ACQUISITION_PIPELINE.md), so acq_session_capture() applying the same
 * wait there is an inference (I) and a DEV-style safety bound. Timeouts are software bounds, not stock values. No data is ever synthesised:
 * a capture is `valid` only when every FPGA transfer succeeded. NOT hardware validated. */
#ifndef ACQ_SESSION_H
#define ACQ_SESSION_H
#include "acq_ctrl.h"
#include "acq_plan.h"
enum { ACQ_ERR_NOCFG = -10, ACQ_ERR_BUF = -11, ACQ_ERR_PLAN = -12 };
enum acq_state { ACQ_NO_CONFIG = 0, ACQ_READY, ACQ_CAPTURING, ACQ_FAULT };
struct acq_capture {
    uint32_t seq;        /* increments on every valid capture */
    int32_t  trig_pos;   /* acq_get_trigger_pos after CH-A done */
    uint32_t count;      /* bytes per channel read */
    uint32_t param;      /* acq_plan.param used for reg 0x16 */
    uint8_t  chb;        /* 1 if channel B was read */
    uint8_t  valid;
    uint8_t  roll;       /* R21: 1 = produced by the roll-step worker fetch (no setup/wait/trigger-position, stock 0x8001747C roll path) */
    uint8_t  partial;    /* R21: roll window not yet full (s[0xE0] != 0): fewer than 300 display columns are covered */
    uint8_t  interp;     /* R23: capture produced by the fast-timebase path (s[0xEF]==1): ring bytes were fetched by acq_session_fast_fetch and resampled elsewhere; rec.valid stays 0 (no raw sample buffer is published) */
};
struct acq_session {
    const struct fpga_ops *ops;
    struct acq_hw_shadow sh;
    struct acq_cfg cfg;
    int64_t  scale_d0;          /* s[0xD0] */
    enum acq_state state;
    uint8_t  roll_skip_b;       /* R22: stock worker 0x8001747C fetches/measures CH-B only when s[0x78] != 0 (0x800177A8, 0x80017898, 0x800179C0): set by the caller for the roll fetch */
    int      last_err;
    uint32_t poll_us, budget_polls;   /* DEV bounds: default 1000 us x 2000 (2 s, the stock max/min constant 0x1E8480 has unknown units) */
    uint8_t *buf[2]; uint32_t cap[2];  /* buffer ownership: caller memory, written only by acq_session_capture */
    struct acq_capture rec;
};
void acq_session_init(struct acq_session *s, const struct fpga_ops *o, uint8_t *bufA, uint32_t capA, uint8_t *bufB, uint32_t capB);
int  acq_session_set_cfg(struct acq_session *s, const struct acq_cfg *c, int64_t scale_d0);   /* validates the float path; state READY */
int  acq_session_norm_fetch(struct acq_session *s, uint8_t *dst, uint32_t start, uint32_t count, unsigned chan, uint32_t param);   /* R24: stock display re-fetch 0x8000F7DC (0x8001C42C path): one read with decimation param; rec/state untouched except FAULT on error */
int  acq_session_capture(struct acq_session *s);                       /* one full cycle; on error: disarm, state FAULT, rec.valid=0 */
/* R21: stock roll-step worker fetch (0x8001747C with s[0xED]!=0, s[0xEE]==0 or the filled roll window): ring start = clamp(head-tail) in roll, count/param from the stock plan,
 * ONE fpga_sample_read per channel and nothing else (no setup_capture, no status wait, no trigger position - the stock worker issues none; the envelope read-out of the same
 * display pass has already configured the read address). Output replaces the session buffers only when every transfer succeeded. Gate: cfg.flag_ed != 0 and cfg.mode != 2 and win_first <= win_last. */
int  acq_roll_fetch_plan(const struct acq_cfg *c, int64_t scale_d0, int32_t *start, struct acq_plan *pl);   /* pure: -1 on invalid geometry */
int  acq_session_roll_fetch(struct acq_session *s);
/* R23 fast-timebase (s[0xEF]==1) fetch primitives: the stock driver 0x8001331C fetches contiguous ring bytes (decimation parameter 1) with 0x8000F7DC and no setup/wait. begin: READY -> CAPTURING, rec.valid=0;
 * fetch: ONE fpga_sample_read (error -> disarm + FAULT, like every other session transfer); end: success -> READY, rec.seq++, rec.interp=1, rec.valid stays 0 (samples are NOT a raw capture). */
int  acq_session_fast_begin(struct acq_session *s);
int  acq_session_fast_fetch(struct acq_session *s, uint8_t *dst, uint32_t start, uint32_t count, unsigned chan);
void acq_session_fast_end(struct acq_session *s, int ok);
int  acq_session_clear_fault(struct acq_session *s);                   /* FAULT -> READY (config retained) */
const uint8_t *acq_session_samples(const struct acq_session *s, unsigned ch, uint32_t *n);   /* NULL unless rec.valid */
int  acq_read_maxmin_cfg(struct acq_session *s, const struct acq_cfg *c, uint8_t *pass0, uint8_t *pass1);   /* R23: same read-out with a caller-derived configuration (zoom second view, stock 0x80022278 -> 0x80011B34 under the zoom timebase parameters) */
int  acq_read_maxmin(struct acq_session *s, uint8_t *pass0, uint8_t *pass1);   /* 0x80011B34 raw readout: 2 passes of 2*n bytes (n<=500) */
#endif
