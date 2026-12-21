/* R23 application-level fast-timebase checks. Fake register transport with deterministic sample bytes (format vectors, NOT an instrument model): they only exercise lifecycle,
 * gating, ownership and failure handling of the native s[0xEF]==1 path. NOT evidence that the fast timebase works on hardware. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "app_usb.h"
static int fails, checks;
#define CK(c) do { checks++; if (!(c)) { fails++; printf("FAIL %d: %s\n", __LINE__, #c); } } while (0)
uint32_t f1c_rd32(uint32_t a) { (void)a; return 0; }
void f1c_wr32(uint32_t a, uint32_t v) { (void)a; (void)v; }
uint8_t f1c_rd8(uint32_t a) { (void)a; return 0; }
void f1c_wr8(uint32_t a, uint8_t v) { (void)a; (void)v; }
uint16_t usb_rd16(uint32_t a) { (void)a; return 0; }
void usb_wr16(uint32_t a, uint16_t v) { (void)a; (void)v; }
static uint32_t status = 3; static int failbr, nbr, nbrbytes;
static int f_wr(uint8_t r, uint32_t v) { (void)r; (void)v; return 0; }
static int f_rd(uint8_t r, uint32_t *v) { *v = r == 0x0F ? status : r == 0x11 ? APP_LINK_TEST_WORD : 0x0100; return 0; }
static int f_bb(uint8_t r) { (void)r; return 0; }
static int f_br(uint8_t *d, uint32_t n) { if (failbr) return FPGA_ERR_TIMEOUT; nbr++; nbrbytes += (int)n; for (uint32_t i = 0; i < n; i++) d[i] = (uint8_t)(60u + ((i * 5u) & 127u)); return 0; }
static int f_be(void) { return 0; }
static int f_dl(uint32_t us) { (void)us; return 0; }
static const struct fpga_ops OPS = { f_wr, f_rd, f_bb, f_br, f_be, f_dl };
static uint32_t pdv; static uint32_t prd(void *c) { (void)c; return pdv; } static void pwr(void *c, uint32_t v) { (void)c; pdv = v; }
static void pcfg(void *c, unsigned p, uint32_t m, unsigned md, unsigned pl) { (void)c; (void)p; (void)m; (void)md; (void)pl; }
static const struct fe_pd PD = { prd, pwr, 0, pcfg };
static uint32_t clk = 0xF0000000u; static uint32_t now(void) { clk -= 3000; return clk; }
static int fresh(struct app *a) { failbr = 0; return app_init(a, &OPS) || app_load_settings(a, NULL, 250000000u) || app_set_hw(a, &PD, now); }
static int warm(struct app *a, unsigned n) { for (unsigned i = 0; i < n && !a->wf_valid; i++) (void)app_step(a); return a->wf_valid && a->phase == APP_RUN; }
int main(void)
{
    static struct app a; static struct app_usb u; struct dso_info in; unsigned found = 0;
    /* ---- A) find a timebase with s[0xEF]==1 through the shared controls (re-derives s[0xEF]/s[0xF0]) ---- */
    CK(fresh(&a) == 0);
    for (unsigned i = 0; i < 40 && a.img[0xEF] != 1; i++) (void)app_ctl_adjust(&a, CTL_TIMEBASE, -1);
    found = a.img[0xEF] == 1; CK(found);
    if (found) {
        CK(a.img[0xF0] != 0 || a.img[0xF1] != 0);
        CK(warm(&a, 4000));
        CK(a.fi_valid == 1 && a.fi_epoch == a.set_epoch && a.wf_src == 3 && a.ses.rec.interp == 1 && a.ses.rec.valid == 0);   /* resampled path; no raw capture published */
        CK(acq_session_samples(&a.ses, 0, NULL) == NULL);                                                                    /* the raw accessor never returns resampled data */
        CK(a.st.valid == 0 && a.sm[0].interp == 1 && a.sm[0].valid == 1);                                                     /* stock engines ran on the resampled columns; native raw stats not computed */
        CK(nbr > 0);
        /* ---- B) USB representation: snapshot flagged, raw export refused ---- */
        CK(app_usb_init(&u, &a, now) == 0); app_usb_publish(&u, &a);
        CK(u.snaps.latest >= 0 && u.snaps.slot[u.snaps.latest].interp == 1 && u.snaps.slot[u.snaps.latest].count == FI_COLS);
        app_usb_info(&u, &in); CK(in.interp == 1);
        /* ---- C) a failing transfer faults the application and publishes nothing ---- */
        CK(fresh(&a) == 0); for (unsigned i = 0; i < 40 && a.img[0xEF] != 1; i++) (void)app_ctl_adjust(&a, CTL_TIMEBASE, -1);
        failbr = 1; for (unsigned i = 0; i < 4000 && a.phase == APP_RUN; i++) (void)app_step(&a);
        CK(a.phase == APP_FAULT && a.fi_valid == 0 && a.wf_valid == 0 && a.fi_runs == 0 && a.ses.state == ACQ_FAULT);
        /* ---- D) settings change invalidates the processed capture (epoch gate) ---- */
        CK(fresh(&a) == 0); for (unsigned i = 0; i < 40 && a.img[0xEF] != 1; i++) (void)app_ctl_adjust(&a, CTL_TIMEBASE, -1);
        CK(warm(&a, 4000) && a.fi_valid); (void)app_ctl_adjust(&a, CTL_TIMEBASE, 1); CK(!(a.fi_valid && a.fi_epoch == a.set_epoch));
    }
    /* ---- E) normal timebases keep the raw path ---- */
    CK(fresh(&a) == 0 && warm(&a, 4000) && a.img[0xEF] == 0 && a.fi_valid == 0 && a.ses.rec.valid == 1 && a.ses.rec.interp == 0 && a.wf_src != 3);
    printf("R23 fast-timebase app: %d checks, %d failures\n", checks, fails);
    return fails != 0;
}
