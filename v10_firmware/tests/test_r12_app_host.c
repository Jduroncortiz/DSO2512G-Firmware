/* R12 application-level checks: readiness gate, timer wraparound, roll-mode refusal, publication only after complete transfers. Fake register transport records
 * writes; no simulated instrument: statuses are set explicitly per check and no waveform is ever fabricated. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "app.h"
static int fails, checks;
#define CK(c) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); } } while (0)
static unsigned nw; static uint8_t wreg[512]; static uint32_t wval[512]; static uint32_t status; static int fail_burst;
static int f_wr(uint8_t r, uint32_t v) { if (nw < 512) { wreg[nw] = r; wval[nw] = v; nw++; } return 0; }
static int f_rd(uint8_t r, uint32_t *v) { *v = r == 0x0F ? status : r == 0x11 ? APP_LINK_TEST_WORD : r == 0x12 ? 0x4020 : 0x0100; return 0; }
static int f_bb(uint8_t r) { (void)r; return 0; }
static int f_br(uint8_t *d, uint32_t n) { if (fail_burst) return FPGA_ERR_TIMEOUT; for (uint32_t i = 0; i < n; i++) d[i] = (uint8_t)(i * 7u); return 0; }
static int f_be(void) { return 0; }
static int f_dl(uint32_t us) { (void)us; return 0; }
static const struct fpga_ops OPS = { f_wr, f_rd, f_bb, f_br, f_be, f_dl };
static uint32_t pdv, npd; static uint32_t prd(void *c) { (void)c; return pdv; }
static void pwr(void *c, uint32_t v) { (void)c; pdv = v; npd++; }
static unsigned ncfg; static void pcfg(void *c, unsigned p, uint32_t m, unsigned md, unsigned pl) { (void)c; (void)p; (void)m; (void)md; (void)pl; ncfg++; }
static const struct fe_pd PD = { prd, pwr, 0, pcfg };
static uint32_t clk = 0xF0000000u; static uint32_t now(void) { clk -= 3000; return clk; }       /* 1 ms per call, down counter */
static int fresh(struct app *a) { return app_init(a, &OPS) || app_load_settings(a, NULL, 250000000u) || app_set_hw(a, &PD, now); }
int main(void)
{
    static struct app a; struct acq_timer t; int r;
    /* timer: counter wraparound (down counter crossing 0) */
    acq_timer_set(&t, 10u, 10u); CK(!acq_timer_expired(&t, 10u - 29u)); CK(acq_timer_expired(&t, 10u - 30u) && t.start == 10u - 30u);
    acq_timer_set(&t, 10u, 10u); CK(!acq_timer_expired(&t, 0xFFFFFFFFu - 18u)); CK(acq_timer_expired(&t, 0xFFFFFFFFu - 19u));      /* start-now wraps: 10-(-20 mod 2^32)=30 */
    CK(app_init(&a, &OPS) == 0 && a.phase == APP_NO_CONFIG);
    CK(app_load_settings(&a, NULL, 250000000u) == 0 && a.phase == APP_RUN && a.use_trig && !a.fe_ready && (a.fe_gaps & APP_GAP_ROLL) && (a.fe_gaps & APP_GAP_CALIB));
    /* stock default calibration (not instrument data): offsets 990000, gains 1000 */
    CK(a.cal[0] == 0x30 && a.cal[1] == 0x1B && a.cal[2] == 0x0F && a.cal[0x80] == 0xE8 && a.cal[0x81] == 0x03);
    /* gate closed without board hooks: no register traffic at all */
    nw = 0; CK(app_step(&a) == APP_ERR_GATED && nw == 0 && !a.fe_ready && a.frames == 0 && !a.st.valid);
    CK(app_set_hw(&a, &PD, now) == 0);
    status = 0; nw = 0; r = app_step(&a);
    CK(r == 0 && a.fe_ready && ncfg == 3 && npd > 0);                                /* front end applied before any capture control */
    unsigned fe_writes = 0, first_cmd = 0; for (unsigned i = 0; i < nw; i++) { if (wreg[i] == 0x1A || wreg[i] == 0x13) fe_writes++; if (!first_cmd && wreg[i] == 1) first_cmd = i + 1; }
    CK(fe_writes >= 2 && (first_cmd == 0 || wreg[0] == 0x1A));
    CK(wreg[0] == 0x1A && wval[0] == 0);                                              /* default trim byte is 0, s[2]==1 default? CH-B path checked via 0x13 count */
    /* arm -> fill timer -> start -> wait; no trigger yet: nothing published */
    for (int i = 0; i < 400 && a.frames == 0; i++) { status = 0; (void)app_step(&a); }
    CK(a.frames == 0 && !a.st.valid && a.img[0xEC] == 2);                           /* waiting for the trigger: forced only by the AUTO timeout, none within ~0.4 s */
    /* trigger + done bits set: transfer succeeds -> published */
    status = 3; r = app_step(&a); CK(r == 0 && a.frames == 1 && a.st.valid && a.st.n > 0);
    /* a failing sample transfer must not publish */
    CK(fresh(&a) == 0);
    status = 0; for (int i = 0; i < 400 && a.img[0xEC] != 2; i++) (void)app_step(&a);
    CK(a.img[0xEC] == 2); fail_burst = 1; status = 3; r = app_step(&a);
    if (getenv("DBG")) printf("r=%d phase=%d frames=%u valid=%d err=%d ses=%d\n", r, a.phase, a.frames, a.st.valid, a.last_err, a.ses.state);
    CK(r != 0 && !a.st.valid && a.frames == 0 && a.phase == APP_FAULT); fail_burst = 0;
    /* roll mode (s[0xED]==1): the stock roll state machine runs; R21: the roll worker fetch publishes roll captures (counted as frames), no trigger frame */
    CK(fresh(&a) == 0); (void)app_step(&a);
    a.img[0xED] = 1; a.img[0xEC] = 0; a.img[0xE8] = 1; status = 3;
    for (int i = 0; i < 400; i++) (void)app_step(&a);
    CK(a.phase == APP_RUN && a.roll_steps > 0 && a.roll_frames > 0 && a.frames == a.roll_frames && a.ses.rec.roll && a.img[0xEC] == 3);
    /* out-of-range float multiplier in roll state -> explicit error, not a fault, nothing published */
    a.img[0xE4] = 0; a.img[0xE5] = 0; a.img[0xE6] = 0x80; a.img[0xE7] = 0x7F; r = 0; for (int i = 0; i < 400 && r != ACQ_TRIG_ERR_ROLL; i++) r = app_step(&a);
    CK(r == ACQ_TRIG_ERR_ROLL && a.phase == APP_RUN && !a.st.valid);
    /* SINGLE: after one trigger the mode returns to STOP and the capture is retained */
    CK(fresh(&a) == 0); CK(app_set_mode(&a, 2) == 0);
    status = 0; for (int i = 0; i < 400 && a.img[0xEC] != 2; i++) (void)app_step(&a);
    status = 3; (void)app_step(&a); CK(a.frames == 1 && a.img[0] == 0 && a.st.valid);
    status = 0; unsigned f = a.frames; for (int i = 0; i < 50; i++) (void)app_step(&a); CK(a.frames == f && a.st.valid);
    printf("R12 app: %d checks, %d failures\n", checks, fails);
    return fails ? 1 : 0;
}
