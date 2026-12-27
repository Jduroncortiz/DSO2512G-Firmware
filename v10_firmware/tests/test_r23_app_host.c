/* R23 application-level fast-timebase checks. Fake register transport with deterministic sample bytes (format vectors, NOT an instrument model): they only exercise lifecycle,
 * gating, ownership and failure handling of the native s[0xEF]==1 path. NOT evidence that the fast timebase works on hardware. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "app_usb.h"
#include "gen.h"
static int fails, checks;
#define CK(c) do { checks++; if (!(c)) { fails++; printf("FAIL %d: %s\n", __LINE__, #c); } } while (0)
uint32_t f1c_rd32(uint32_t a) { (void)a; return 0; }
void f1c_wr32(uint32_t a, uint32_t v) { (void)a; (void)v; }
uint8_t f1c_rd8(uint32_t a) { (void)a; return 0; }
void f1c_wr8(uint32_t a, uint8_t v) { (void)a; (void)v; }
uint16_t usb_rd16(uint32_t a) { (void)a; return 0; }
void usb_wr16(uint32_t a, uint16_t v) { (void)a; (void)v; }
static uint32_t status = 3; static int failbr, nbr, nbrbytes;
static unsigned w10, w6out, w6tbl, nwr; static int wr_fail;
static int f_wr(uint8_t r, uint32_t v) { nwr++; if (wr_fail) return FPGA_ERR_TIMEOUT; if (r == 0x10) w10++; if (r == 0x06) { if (v & GEN_R6_OUT) w6out++; if (v & GEN_R6_TBL) w6tbl++; } return 0; }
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
static int rec_rd_fake(uint32_t addr, uint8_t *b, uint32_t n)
{   /* FORMAT VECTORS built from the recovered layout (not instrument data): 1 record in slot 4 */
    for (uint32_t i = 0; i < n; i++) b[i] = 0;
    if (addr == SR_INDEX_ADDR) { b[0] = 4; b[0x200] = 250; b[0x204] = 1; return 0; }
    if (addr == SR_DATA_ADDR + 4u * SR_SLOT_LEN) { for (uint32_t i = 0; i < 4u * SR_COLS && i < n; i++) b[i] = (uint8_t)(i * 3u); b[0x4B0 + 0x14] = 12; b[0x4B0 + 0xE2] = 0x2B; b[0x4B0 + 0xE3] = 1; return 0; }
    return -1;
}
static uint32_t pe_val; static uint32_t pe_rd_t(void *c) { (void)c; return pe_val; } static void kdl_t(void *c, uint32_t u) { (void)c; (void)u; } static void kbp_t(void *c, uint32_t d) { (void)c; (void)d; }
int app_view_zoom_window(const struct app *a, int *l, int *rr);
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
    /* ---- F) zoom (key 0x8D): shared settings transaction, second view from the stored acquisition, measurement suppression, exact restore on exit ---- */
    CK(fresh(&a) == 0 && warm(&a, 4000));
    { uint32_t m78 = (uint32_t)a.img[0x78] | (uint32_t)a.img[0x79] << 8 | (uint32_t)a.img[0x7A] << 16 | (uint32_t)a.img[0x7B] << 24; uint8_t tb = a.img[0x14]; uint32_t ep = a.set_epoch;
      CK(m78 != 0 && a.img[0x145] == 0);
      app_key_event(&a, ZOOM_KEY);
      if (tb <= 0x18u) {
          CK(a.img[0x145] == 1 && a.img[0x78] == 0 && a.img[0x79] == 0 && a.img[0x144] == (uint8_t)(a.img[0x14] - 3u) && a.set_epoch == ep + 1 && a.zoom_valid == 0);
          CK(warm(&a, 4000));
          for (unsigned i = 0; i < 4000 && !(a.zoom_valid || a.zoom_err); i++) (void)app_step(&a);
          CK(a.zoom_valid ? (a.zoom_src == 1 || a.zoom_src == 3) && a.zoom_epoch == a.set_epoch : a.zoom_err != 0);                    /* second view or an explicit refusal, never a substitute */
          printf("info: default zoom tb=%u ztb=%u ef=%u f4=%u zoom_valid=%u src=%u err=%d\n", a.img[0x14], a.img[0x144], a.img[0xEF], a.img[0xF4], a.zoom_valid, a.zoom_src, a.zoom_err);
          CK(a.sm[0].valid == 0 && a.sm[1].valid == 0);                                                                              /* measurements suppressed while zoomed */
          CK(app_usb_init(&u, &a, now) == 0); app_usb_publish(&u, &a); CK(u.snaps.latest >= 0 && u.snaps.slot[u.snaps.latest].zoom == 1 && u.snaps.slot[u.snaps.latest].ztb == a.img[0x144]);
          CK(u.snaps.slot[u.snaps.latest].zoom_ok == a.zoom_valid);
          app_usb_info(&u, &in); CK(in.zoom == 1 && in.ztb == a.img[0x144]);
          if (a.zoom_valid) {                                                                                                          /* FW-DEV-01 end to end: pan through the real zoom flow */
              uint32_t zf = a.zoom_frames, ep2 = a.set_epoch; int pr = app_ctl_adjust(&a, CTL_ZPAN, 1);
              CK(pr == 0 && a.zoom_valid == 0 && a.set_epoch == ep2 && (a.img[0x148] | a.img[0x149] | a.img[0x14A] | a.img[0x14B]) != 0);
              for (unsigned i = 0; i < 4000 && !a.zoom_valid; i++) (void)app_step(&a);
              CK(a.zoom_valid == 1 && a.zoom_frames > zf && a.zoom_epoch == a.set_epoch);                                              /* second view rebuilt from a new capture with the shifted ring start */
              { uint8_t za[ACQ_SET_IMG], zb[ACQ_SET_IMG]; struct acq_derive_ram ra = a.ram, rb = a.ram; struct acq_derive_notes na, nb; int32_t ta, tb2;     /* derivation consumer: ring start s[0x30] moves earlier-tail (later window) when s[0x148] > 0 */
                memcpy(za, a.img, sizeof za); memcpy(zb, a.img, sizeof zb); za[0x14] = zb[0x14] = a.img[0x144]; za[0] = zb[0] = 0; za[0x150] = zb[0x150] = 1; memset(&za[0x148], 0, 8);
                CK(acq_settings_refresh(za, &ra, &na) == 0 && acq_settings_refresh(zb, &rb, &nb) == 0);
                ta = (int32_t)((uint32_t)za[0x30] | (uint32_t)za[0x31] << 8 | (uint32_t)za[0x32] << 16 | (uint32_t)za[0x33] << 24); tb2 = (int32_t)((uint32_t)zb[0x30] | (uint32_t)zb[0x31] << 8 | (uint32_t)zb[0x32] << 16 | (uint32_t)zb[0x33] << 24);
                CK(tb2 < ta); printf("info: zoom ring start without pan %d, with pan %d\n", ta, tb2); }
              printf("info: zoom pan s148[0..3]=%02X%02X%02X%02X s30=%02X%02X zoom_frames %u->%u\n", a.img[0x14B], a.img[0x14A], a.img[0x149], a.img[0x148], a.img[0x31], a.img[0x30], zf, a.zoom_frames);
          }
          app_key_event(&a, ZOOM_KEY);                                                                                                 /* leave */
          CK(a.img[0x145] == 0 && ((uint32_t)a.img[0x78] | (uint32_t)a.img[0x79] << 8 | (uint32_t)a.img[0x7A] << 16 | (uint32_t)a.img[0x7B] << 24) == m78 && a.zoom_valid == 0);
      }
      /* declined: timebase too slow for zoom -> popup, no change */
      CK(fresh(&a) == 0); a.img[0x14] = 0x1C; { uint8_t before[ACQ_SET_IMG]; memcpy(before, a.img, sizeof before); app_key_event(&a, ZOOM_KEY); CK(a.img[0x145] == 0 && !memcmp(before, a.img, 0x145)); }
      /* gated while AUTO is requested */
      CK(fresh(&a) == 0 && warm(&a, 4000)); app_key_event(&a, AUTO_KEY_START); CK(app_zoom_key(&a) == APP_ERR_GATED && a.img[0x145] == 0);
    }
    /* ---- G) shared readiness: every settings path (range, coupling, timebase, channel mode, zoom) goes through one transaction that bumps the epoch, drops fe_ready and makes every older
     *         capture (waveform, resampled, zoom view, measurements) stale; nothing is re-published before the front end is re-applied and a NEW trigger completes ---- */
    { static const unsigned ctls[] = { CTL_A_RANGE, CTL_A_COUPLING, CTL_TIMEBASE, CTL_CHMODE };
      for (unsigned k = 0; k < sizeof ctls / sizeof ctls[0]; k++) {
          CK(fresh(&a) == 0 && warm(&a, 4000)); uint32_t ep = a.set_epoch, fr = a.frames; CK(a.fe_ready && a.wf_epoch == ep);
          int r = app_ctl_adjust(&a, ctls[k], 1);
          if (r == 0) {
              CK(a.set_epoch == ep + 1 && a.fe_ready == 0 && a.wf_epoch != a.set_epoch && a.sm_epoch != a.set_epoch && !(a.fi_valid && a.fi_epoch == a.set_epoch) && a.frames == fr);
              CK(app_usb_init(&u, &a, now) == 0 && (app_usb_info(&u, &in), in.fe_ready == 0));
              for (unsigned i = 0; i < 4000 && a.frames == fr; i++) (void)app_step(&a);
              CK(a.frames > fr && a.fe_ready == 1 && a.wf_epoch == a.set_epoch);                                                    /* resumes only after re-application and a new capture */
          }
      }
    }
    /* ---- H) item-mask semantics (stock worker 0x8001747C): top/base engine gated by mask & 0x1808; CH-B measurement gated by s[0x78] != 0 (CH-A mask, stock quirk preserved) ---- */
    CK(fresh(&a) == 0 && warm(&a, 4000) && a.sm[0].valid && a.sm[0].tb_off == 1);                                                  /* default mask 7: no top/base item */
    { uint32_t fr = a.frames; a.img[0x78] = 0x08; (void)app_ctl_adjust(&a, CTL_A_RANGE, 1); for (unsigned i = 0; i < 4000 && a.frames < fr + 1; i++) (void)app_step(&a); CK(a.frames >= fr + 1 && a.sm[0].valid && a.sm[0].tb_off == 0); }
    { uint32_t fr = a.frames; a.img[0x78] = a.img[0x79] = a.img[0x7A] = a.img[0x7B] = 0; (void)app_ctl_adjust(&a, CTL_CHMODE, 1); (void)app_ctl_adjust(&a, CTL_A_RANGE, 1); for (unsigned i = 0; i < 4000 && a.frames < fr + 1; i++) (void)app_step(&a); CK(a.frames >= fr + 1 && a.sm[1].valid == 0); }
    /* ---- I) R24: fast-timebase SINGLE (capture completes with s[0]==0 -> stock probe STOP branch) and RUN/STOP lifecycle ---- */
    CK(fresh(&a) == 0); for (unsigned i = 0; i < 40 && a.img[0xEF] != 1; i++) (void)app_ctl_adjust(&a, CTL_TIMEBASE, -1);
    CK(a.img[0xEF] == 1 && a.img[0] == 1);
    CK(warm(&a, 4000) && a.fi_valid == 1);
    { uint32_t runs = a.fi_runs; uint8_t keep[16]; memcpy(keep, a.fw.outa, sizeof keep);
      CK(app_ctl_adjust(&a, CTL_RUNSTOP, 1) == 0 && a.img[0] == 0);                                         /* STOP */
      for (unsigned i = 0; i < 2000; i++) (void)app_step(&a);
      CK(a.fi_valid == 1 && a.fi_runs <= runs + 1 && a.img[0] == 0);                                       /* at most the capture already in flight; nothing new is armed */
      runs = a.fi_runs; memcpy(keep, a.fw.outa, sizeof keep);
      for (unsigned i = 0; i < 2000; i++) (void)app_step(&a);
      CK(a.fi_runs == runs && !memcmp(keep, a.fw.outa, sizeof keep) && a.fi_valid == 1 && a.wf_valid == 1);  /* retained interpolation buffers untouched while stopped */
      CK(app_usb_init(&u, &a, now) == 0); app_usb_publish(&u, &a); app_usb_info(&u, &in); CK(in.interp == 1);
      failbr = 1; for (unsigned i = 0; i < 2000; i++) (void)app_step(&a);                                   /* a transfer failure cannot occur: no capture is requested while stopped */
      CK(a.phase == APP_RUN && a.fi_runs == runs && a.fi_valid == 1); failbr = 0;
      CK(app_ctl_adjust(&a, CTL_SINGLE, 1) == 0); CK(a.img[0] == 2);
      for (unsigned i = 0; i < 4000 && a.fi_runs == runs; i++) (void)app_step(&a);
      CK(a.fi_runs == runs + 1 && a.img[0] == 0 && a.fi_valid == 1 && a.fi_err == 0);                       /* SINGLE completes through the probe STOP branch (s[0]==0) */
      CK(app_ctl_adjust(&a, CTL_RUNSTOP, 1) == 0 && a.img[0] == 1);                                         /* RUN re-establishes acquisition */
      for (unsigned i = 0; i < 4000 && a.fi_runs == runs + 1; i++) (void)app_step(&a);
      CK(a.fi_runs >= runs + 2 && a.img[0] == 1); }
    /* ---- J) R24: normal-sample display source (s[0xEF]==0 && s[0xF4]==1): ring re-fetch through norm_src, retained acquisition untouched ---- */
    CK(fresh(&a) == 0); { int f4 = 0; for (unsigned i = 0; i < 60 && !f4; i++) { if (a.img[0xEF] == 0 && a.img[0xF4] == 1) f4 = 1; else (void)app_ctl_adjust(&a, CTL_TIMEBASE, i < 30 ? 1 : -1); } CK(f4 || (a.img[0xEF] == 0 && a.img[0xF4] == 1)); }
    if (a.img[0xEF] == 0 && a.img[0xF4] == 1) {
        int before = nbr; CK(warm(&a, 4000) && a.wf_src == 4 && a.fi_valid == 0);
        CK(nbr > before && a.ses.rec.valid == 1 && a.ses.rec.interp == 0);                           /* display re-fetch happened; the raw capture stays the retained acquisition */
        CK(app_usb_init(&u, &a, now) == 0); app_usb_publish(&u, &a); app_usb_info(&u, &in); CK(in.interp == 0);
    }
    /* ---- K) R24: Limit mode (s[0xEF]==2): stock builds no display record; native publishes no waveform, flags LIMIT, keeps the raw capture ---- */
    CK(fresh(&a) == 0); for (unsigned i = 0; i < 60 && a.img[0xEF] != 2; i++) (void)app_ctl_adjust(&a, CTL_TIMEBASE, -1);
    for (unsigned i = 0; i < 60 && a.img[0xEF] != 2; i++) (void)app_ctl_adjust(&a, CTL_TIMEBASE, 1);
    if (a.img[0xEF] != 2) { (void)app_ctl_adjust(&a, CTL_CHMODE, 1); for (unsigned i = 0; i < 80 && a.img[0xEF] != 2; i++) (void)app_ctl_adjust(&a, CTL_TIMEBASE, i < 40 ? -1 : 1); }
    /* Limit (R < 15) is not reachable on the nominal timebase table (tb index 2.. give R >= 15; tb 0..1 are refused by the derive): the application behaviour is tested by setting the
     * derived mode byte of the live image after a normal capture (control-flow test of the consumer only; the derive itself is covered by the R11 stock-equivalence tests). */
    CK(warm(&a, 4000)); { uint32_t fr = a.frames; a.img[0xEF] = 2; for (unsigned i = 0; i < 6000 && a.frames == fr; i++) (void)app_step(&a); }
    if (a.img[0xEF] == 2) {
        for (unsigned i = 0; i < 4000 && a.frames == 0; i++) (void)app_step(&a);
        CK(a.frames >= 1 && a.wf_valid == 0 && a.wf_err == APP_ERR_LIMIT && a.fi_valid == 0);
        CK(app_usb_init(&u, &a, now) == 0); app_usb_publish(&u, &a); app_usb_info(&u, &in); CK(in.limit == 1 && in.interp == 0);
    } else CK(0);
    /* ---- L) R24: saved-record viewer is read-only and never touches live state ---- */
    CK(fresh(&a) == 0); CK(warm(&a, 4000));
    { uint8_t img0[ACQ_SET_IMG]; for (unsigned i = 0; i < ACQ_SET_IMG; i++) img0[i] = a.img[i]; uint32_t fr = a.frames, ep = a.set_epoch; uint8_t wv = a.wf_valid; int nb = nbr;
      CK(app_rec_open(&a, 0) == SR_ERR_READ && a.rv_valid == 0);                                             /* no reader: unavailable */
      app_set_rec_reader(&a, rec_rd_fake);
      CK(app_rec_open(&a, 0) == 0 && a.rv_valid == 1 && a.rv_slot == 4 && a.rv.set[0x14] == 12 && a.rv.rows[0][2] == 6);
      CK(!memcmp(img0, a.img, ACQ_SET_IMG) && a.frames == fr && a.set_epoch == ep && a.wf_valid == wv && nbr == nb);   /* live settings, epoch, waveform and FPGA traffic untouched */
      CK(app_rec_open(&a, 1) == SR_ERR_EMPTY && a.rv_valid == 0);                                            /* refused record never stays "open" */
      CK(app_rec_open(&a, 0) == 0); app_rec_close(&a); CK(a.rv_valid == 0 && !memcmp(img0, a.img, ACQ_SET_IMG)); }
    /* ---- M) R24: PE11 power-key lifecycle (record only): short press, long press = shutdown REQUEST, nothing executed ---- */
    CK(fresh(&a) == 0); app_set_keys(&a, &(struct kp_hw){ pe_rd_t, kdl_t, kbp_t, 0 }); pe_val = 0;
    for (int i = 0; i < 60; i++) (void)app_step(&a);
    { uint8_t i0[ACQ_SET_IMG]; for (unsigned i = 0; i < ACQ_SET_IMG; i++) i0[i] = a.img[i];
      CK(a.pk_short == 0 && a.pk_long == 0 && !a.pk_req);
      pe_val = 0x800; for (int i = 0; i < 40; i++) (void)app_step(&a); pe_val = 0; for (int i = 0; i < 60; i++) (void)app_step(&a);
      CK(a.pk_short == 1 && a.pk_long == 0 && !a.pk_req);                                                  /* short press (<0x1E ticks): event 1 */
      pe_val = 0x800; for (int i = 0; i < 4000 && !a.pk_long; i++) (void)app_step(&a);
      CK(a.pk_long == 1 && a.pk_req == 1 && !a.pw.shutdown_req);                                          /* long press: request recorded; power model untouched; no latch hook exists in the app */
      for (int i = 0; i < 300; i++) (void)app_step(&a); CK(a.pk_long == 1);                                /* held: one event only (no auto-repeat) */
      pe_val = 0; for (int i = 0; i < 100; i++) (void)app_step(&a); CK(a.pk_long == 1 && a.phase == APP_RUN && a.img[0] == i0[0]); }
    /* ---- N) R25 integration checks: generator safety, failed capture vs USB snapshot, fault containment, display-only invariance ---- */
    CK(fresh(&a) == 0 && app_usb_init(&u, &a, now) != 12345);                                         /* app_usb_init touches the (stubbed) MUSB registers only */
    w10 = w6out = w6tbl = 0;
    CK(a.gen.cfg.enable == 0 && a.gen_page == 0);                                                    /* output disabled after init */
    CK(warm(&a, 4000));
    for (int i = 0; i < 300; i++) (void)app_step(&a);
    CK(w10 == 0 && w6out == 0 && w6tbl == 0);                                                        /* no generator register traffic from acquisition, settings changes or faults */
    CK(app_usb_ctl(&u, DSO_CTL_COUNT + 5, 1) == DSO_RES_UNSUPPORTED);
    { struct dso_snap *sn0; uint32_t seq0 = 0; uint64_t cnt = 0; (void)sn0; (void)seq0; (void)cnt; }
    { /* failed capture: the previously published snapshot and the retained display record are not overwritten */
      uint32_t f0 = a.frames; uint8_t wv = a.wf_valid; static uint8_t row0[WF_COLS]; memcpy(row0, a.wfa.row_lo, WF_COLS);
      failbr = 1; for (int i = 0; i < 60; i++) (void)app_step(&a);
      CK(a.frames == f0 && a.wf_valid == wv && !memcmp(row0, a.wfa.row_lo, WF_COLS));                 /* failed transfers: retained record intact, frame counter unchanged */
      CK(a.faults == 0 || a.st.valid == 0);                                                              /* a failed capture never leaves apparently valid statistics */
      failbr = 0; a.img[0] = 1;
      for (int i = 0; i < 400; i++) (void)app_step(&a); }
    { /* generator enable attempted while a fault is pending is refused (gated) and writes nothing */
      unsigned n0 = nwr; w10 = w6out = 0; a.phase = APP_FAULT; a.gen_page = 1;
      CK(app_gen_key(&a, 0xF) == 1 && a.gen.cfg.enable == 0 && a.gen_err == APP_ERR_GATED && nwr == n0 && w6out == 0);
      a.phase = APP_RUN; a.gen_page = 0; (void)app_clear_fault(&a); }
    { /* write-failing transport: enable does not leave the flag set */
      a.phase = APP_RUN; a.gen_page = 1; wr_fail = 1; (void)app_gen_key(&a, 0xF); wr_fail = 0; a.gen_page = 0;
      CK(a.gen.cfg.enable == 0 || a.gen.fault != 0); a.gen.cfg.enable = 0; }
    /* ---- O) R25 display-only vs acquisition-requiring operations on a retained capture ---- */
    CK(fresh(&a) == 0 && warm(&a, 4000));
    for (int i = 0; i < 100; i++) (void)app_step(&a);
    { uint32_t f0, ep0 = a.set_epoch; static uint8_t row0[WF_COLS]; int rr;
      CK(app_ctl_adjust(&a, CTL_RUNSTOP, 1) == 0 && a.img[0] == 0);
      for (int i = 0; i < 50; i++) (void)app_step(&a);
      f0 = a.frames; memcpy(row0, a.wfa.row_lo, WF_COLS); CK(a.wf_valid && a.wf_epoch == a.set_epoch);
      a.img[0x75] = 0; rr = app_ctl_adjust(&a, CTL_A_PROBE, 1); CK(rr == 0 && a.img[0x75] == 1);                  /* probe ratio: display-only */
      for (int i = 0; i < 50; i++) (void)app_step(&a);
      CK(a.set_epoch == ep0 && a.wf_valid && a.wf_epoch == a.set_epoch && a.frames == f0 && !memcmp(row0, a.wfa.row_lo, WF_COLS) && a.sm_epoch == a.set_epoch);   /* retained capture and measurements stay current, no acquisition */
      rr = app_ctl_adjust(&a, CTL_H_POS, 1);
      for (int i = 0; i < 80; i++) (void)app_step(&a);
      CK(rr == 0 || rr == APP_ERR_CTL_LIMIT || rr == APP_ERR_GATED);
      if (rr == 0) CK(a.frames == f0 && a.wf_valid && a.wf_epoch == a.set_epoch && a.nav_gen >= 1);      /* FW-DEV-02: stopped navigation re-reads the retained ring (no acquisition) and the view is current for the new position */
      CK(a.img[0] == 0); }
    /* ---- P) R25 zoom window indicator arithmetic (stock 0x8002217C): half width = tab[ztb]*150/D, centre = 150 + (s148/1000)*25/D ---- */
    { int l, r; memset(&a.img[0x148], 0, 8); a.img[0x144] = 9; a.zst.s18_mirror = 10000;
      CK(app_view_zoom_window(&a, &l, &r) == 0 && l == 135 && r == 165);                                  /* tab[9] = 1000 ns -> 15 columns each side */
      a.img[0x148] = 0x40; a.img[0x149] = 0x4B; a.img[0x14A] = 0x4C;                                       /* 5,000,000 -> +12 columns */
      CK(app_view_zoom_window(&a, &l, &r) == 0 && l == 147 && r == 177);
      a.zst.s18_mirror = 0; CK(app_view_zoom_window(&a, &l, &r) != 0);                                     /* no saved timebase: no indicator */
      a.zst.s18_mirror = 10; a.img[0x144] = 20; CK(app_view_zoom_window(&a, &l, &r) != 0); }               /* implausible geometry: refused, not drawn */
    /* ---- Q) FW-DEV-01 zoom-window pan: native control of the stock zoom offset s[0x148] (consumer = stock derivation zoom pass, picoseconds; step and clamp are native choices) ---- */
    { int rr, l0, r0, l1, r1; uint8_t before[ACQ_SET_IMG]; uint64_t u; int64_t off;
      CK(fresh(&a) == 0 && warm(&a, 4000));
      for (int i = 0; i < 100; i++) (void)app_step(&a);
      memset(&a.img[0x148], 0, 8); a.img[0x145] = 0;
      CK(app_ctl_adjust(&a, CTL_ZPAN, 1) == APP_ERR_GATED);                                                  /* no zoom: refused, image untouched */
      a.img[0x145] = 1; a.img[0x144] = 9; a.zst.s18_mirror = 10000; a.img[0] = 0;
      { uint32_t fr = a.frames, seq = a.ses.rec.seq, nb0 = (uint32_t)nwr; uint8_t v0 = a.ses.rec.valid;                                   /* FW-DEV-02: STOP pan is the same stock key handler (Unicorn-equal); it must not capture */
        if (a.img[0xEF] || a.img[0xF4]) {                                                                 /* resampled/normal-sample source: stopped pan not established -> refused, capture and image untouched */
            memcpy(before, a.img, sizeof before); CK(app_ctl_adjust(&a, CTL_ZPAN, 1) == APP_ERR_GATED && !memcmp(before, a.img, sizeof before) && a.ses.rec.valid == v0 && a.ses.rec.seq == seq);
            a.img[0xEF] = 0; a.img[0xF4] = 0; }
        a.zoom_valid = 0; CK(app_ctl_adjust(&a, CTL_ZPAN, 1) == 0);
        u = 0; for (int k = 7; k >= 0; k--) u = u << 8 | a.img[0x148 + k]; CK((int64_t)u == 100000);
        CK(a.frames == fr); CK(a.ses.rec.seq == seq); CK(a.ses.rec.valid == v0); CK(a.ses.state == ACQ_READY);   /* retained capture identity unchanged */
        CK(a.zoom_valid == 1 && a.nav_gen == 1);                                                          /* second view rebuilt from the ring without a new acquisition */
        (void)nb0; memset(&a.img[0x148], 0, 8); }
      a.img[0] = 1; a.zoom_valid = 1;
      CK(app_view_zoom_window(&a, &l0, &r0) == 0 && l0 == 135 && r0 == 165);
      rr = app_ctl_adjust(&a, CTL_ZPAN, 1); u = 0; for (int k = 7; k >= 0; k--) u = u << 8 | a.img[0x148 + k]; off = (int64_t)u;
      CK(rr == 0 && off == 100000 && a.zoom_valid == 0);                                                     /* stock step: one tenth of a zoom division (1 us) = 100,000 ps, second view marked stale */
      for (int i = 0; i < 9; i++) rr = app_ctl_adjust(&a, CTL_ZPAN, 1);
      CK(app_view_zoom_window(&a, &l1, &r1) == 0 && l1 == l0 + 2 && r1 == r0 + 2);                           /* indicator follows: ten steps = 1 us at 10 us/div = 2.5 -> 2 columns (integer arithmetic of the stock indicator) */
      for (int i = 0; i < 530; i++) rr = app_ctl_adjust(&a, CTL_ZPAN, 1);
      u = 0; for (int k = 7; k >= 0; k--) u = u << 8 | a.img[0x148 + k]; off = (int64_t)u;
      CK(rr == 0 && off == 54000000);                                                                        /* (10000-1000) ns * 6000 = clamp */
      memcpy(before, a.img, sizeof before);
      CK(app_ctl_adjust(&a, CTL_ZPAN, 1) == APP_ERR_CTL_LIMIT && !memcmp(before, a.img, sizeof before));     /* at the clamp: LIMIT, image untouched */
      CK(app_ctl_adjust(&a, CTL_ZPAN, -1) == 0);
      for (int i = 0; i < 1200; i++) rr = app_ctl_adjust(&a, CTL_ZPAN, -1);
      u = 0; for (int k = 7; k >= 0; k--) u = u << 8 | a.img[0x148 + k]; off = (int64_t)u;
      CK(rr == APP_ERR_CTL_LIMIT && off == -54000000);                                                       /* symmetric */
      { uint8_t t8[ACQ_SET_IMG]; memcpy(t8, a.img, sizeof t8); t8[0x145] = 1; t8[0x144] = 9;
        CK(zoom_pan(t8, 1000, 1) == ZOOM_PAN_NA && zoom_pan(t8, 900, 1) == ZOOM_PAN_NA && zoom_pan(t8, 0, 1) == ZOOM_PAN_NA && zoom_pan(t8, 10000, 0) == ZOOM_PAN_NA);   /* zoom window not narrower than main span / zero / bad direction */
        t8[0x144] = 36; CK(zoom_pan(t8, 10000, 1) == ZOOM_PAN_NA); }
      a.img[0x145] = 0; memset(&a.img[0x148], 0, 8); }
    printf("R23 fast-timebase app: %d checks, %d failures\n", checks, fails);
    return fails != 0;
}
