/* R21 application-level roll checks. Fake register transport with deterministic byte patterns (format vectors, NOT an instrument model): they only exercise control flow,
 * ownership and gating of the roll path. NOT evidence that roll acquisition works on hardware. */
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
static uint32_t status = 3, nbr, fail_len; static unsigned br_len[4096], nwr;
static int f_wr(uint8_t r, uint32_t v) { (void)r; (void)v; nwr++; return 0; }
static int f_rd(uint8_t r, uint32_t *v) { *v = r == 0x0F ? status : r == 0x11 ? APP_LINK_TEST_WORD : r == 0x12 ? 0x4020 : 0x0100; return 0; }
static int f_bb(uint8_t r) { (void)r; return 0; }
static int f_br(uint8_t *d, uint32_t n) { if (fail_len && n == fail_len) return FPGA_ERR_TIMEOUT; if (nbr < 4096) br_len[nbr] = n; nbr++; for (uint32_t i = 0; i < n; i++) d[i] = (uint8_t)(40u + ((i / 2u) * 3u + (i & 1u) * 9u + nbr * 40u) % 120u); return 0; }
static int f_be(void) { return 0; }
static int f_dl(uint32_t us) { (void)us; return 0; }
static const struct fpga_ops OPS = { f_wr, f_rd, f_bb, f_br, f_be, f_dl };
static uint32_t pdv; static uint32_t prd(void *c) { (void)c; return pdv; } static void pwr(void *c, uint32_t v) { (void)c; pdv = v; }
static void pcfg(void *c, unsigned p, uint32_t m, unsigned md, unsigned pl) { (void)c; (void)p; (void)m; (void)md; (void)pl; }
static const struct fe_pd PD = { prd, pwr, 0, pcfg };
static uint32_t clk = 0xF0000000u; static uint32_t now(void) { clk -= 3000; return clk; }
static int fresh(struct app *a) { return app_init(a, &OPS) || app_load_settings(a, NULL, 250000000u) || app_set_hw(a, &PD, now); }
static unsigned ncap; static void on_cap(void *c, struct app *a) { (void)c; (void)a; ncap++; }
int main(void)
{
    static struct app a; static struct app_usb u; unsigned i, rf;
    /* ---- A) roll keeps the derived EF/F4 = 0 for every roll-capable timebase (buffer path / fast-timebase interpolation is unreachable in roll) ---- */
    CK(fresh(&a) == 0);
    { unsigned seen = 0;
      for (unsigned tb = 0; tb < 36; tb++) for (unsigned chb = 0; chb < 2; chb++) for (unsigned md = 1; md < 3; md++) {
          uint8_t img[ACQ_SET_IMG]; struct acq_derive_ram ram = a.ram; struct acq_derive_notes nt; memcpy(img, a.img, sizeof img);
          img[0x14] = (uint8_t)tb; img[2] = (uint8_t)chb; img[0] = (uint8_t)md; img[0xF7] = 1; img[1] = 1;
          if (acq_settings_refresh(img, &ram, &nt)) continue;
          if (img[0xED]) { seen++; CK(img[0xEF] == 0 && img[0xF4] == 0); }
      }
      CK(seen >= 40); }
    /* ---- B) roll cycle: display pass (50 ms) + worker fetch (200 ms) ---- */
    memset(&u, 0, sizeof u); CK(fresh(&a) == 0); u.app = &a; dso_snap_init(&u.snaps); a.on_capture = app_usb_publish; a.on_capture_ctx = &u;
    (void)app_step(&a); a.img[0xED] = 1; a.img[0xEC] = 0; a.img[0xE8] = 1; status = 3; nbr = 0;
    for (i = 0; i < 1500 && a.roll_frames < 3; i++) (void)app_step(&a);
    CK(a.phase == APP_RUN && a.img[0xEC] == 3 && a.roll_frames >= 3 && a.frames == a.roll_frames && a.ses.rec.roll == 1 && a.ses.rec.valid);
    CK(a.wf_frames >= a.roll_frames && a.wf_valid && a.wf_src == 1);                      /* every worker pass was preceded by an envelope display pass (stock order) */
    { int32_t st; struct acq_plan pl; CK(acq_roll_fetch_plan(&a.ses.cfg, a.set.scale_d0, &st, &pl) == 0 && a.ses.rec.count == pl.count && a.ses.rec.param == pl.param); }
    CK(a.ses.rec.partial == (a.ses.cfg.win_first != 0));
    if (a.ses.rec.partial) CK(a.sm[0].tim == 0);                                          /* partial window: no frequency/duty */
    CK(u.snaps.latest >= 0 && u.snaps.slot[u.snaps.latest].roll == 1 && u.snaps.slot[u.snaps.latest].partial == a.ses.rec.partial);
    /* full window: timing becomes available (nominal) when the engine finds pairs; the flag path must at least not be suppressed */
    a.img[0xEE] = 1; a.img[0xE0] = 0; a.img[0xE1] = 0; rf = a.roll_frames;
    for (i = 0; i < 1500 && a.roll_frames < rf + 2; i++) (void)app_step(&a);
    CK(a.roll_frames >= rf + 2 && a.ses.rec.partial == 0 && u.snaps.slot[u.snaps.latest].partial == 0);
    /* ---- C) a failed worker transfer cannot publish; the previous snapshot stays intact and the application faults ---- */
    { int32_t st; struct acq_plan pl; uint32_t pid = u.snaps.slot[u.snaps.latest].id, pcap = u.snaps.slot[u.snaps.latest].acq_seq; uint8_t keep = u.snaps.slot[u.snaps.latest].a[0]; unsigned nc = 0, k;
      CK(acq_roll_fetch_plan(&a.ses.cfg, a.set.scale_d0, &st, &pl) == 0 && pl.count != 2u * ((unsigned)a.ses.cfg.win_last - a.ses.cfg.win_first + 1u));   /* distinguishes the fetch from the envelope read-out */
      fail_len = 1000; rf = a.roll_frames; (void)nc; CK(pl.count >= 1000 && 2u * ((unsigned)a.ses.cfg.win_last - a.ses.cfg.win_first + 1u) != 1000);   /* fpga_sample_read bursts in 1000-byte chunks (stock 0x8000F894); the envelope read-out is 600 bytes here */
      for (k = 0; k < 1500 && a.phase != APP_FAULT; k++) (void)app_step(&a);
      fail_len = 0; if (getenv("DBG")) printf("phase=%d st=%d rec=%d rf=%u/%u wf=%d latest=%d id=%u/%u cap=%u/%u k=%u\n", a.phase, a.st.valid, a.ses.rec.valid, a.roll_frames, rf, a.wf_valid, u.snaps.latest, u.snaps.slot[u.snaps.latest].id, pid, u.snaps.slot[u.snaps.latest].acq_seq, pcap, k);
      CK(a.phase == APP_FAULT && !a.st.valid && !a.ses.rec.valid && a.roll_frames == rf && a.wf_valid == 0);
      CK(u.snaps.slot[u.snaps.latest].id == pid && u.snaps.slot[u.snaps.latest].acq_seq == pcap && u.snaps.slot[u.snaps.latest].a[0] == keep); }
    /* ---- D) STOP retains the last valid roll capture and fetches nothing more ---- */
    memset(&u, 0, sizeof u); CK(fresh(&a) == 0); u.app = &a; dso_snap_init(&u.snaps); a.on_capture = app_usb_publish; a.on_capture_ctx = &u; ncap = 0;
    (void)app_step(&a); a.img[0xED] = 1; a.img[0xEC] = 0; a.img[0xE8] = 1; status = 3;
    for (i = 0; i < 1500 && a.roll_frames < 2; i++) (void)app_step(&a);
    CK(a.roll_frames >= 2);
    a.img[0] = 0;
    for (i = 0; i < 60; i++) (void)app_step(&a);
    rf = a.roll_frames; { uint32_t seq = a.ses.rec.seq; unsigned wv = a.wf_valid, bursts = nbr;
      for (i = 0; i < 600; i++) (void)app_step(&a);
      CK(a.roll_frames == rf && a.ses.rec.seq == seq && a.wf_valid == wv && nbr == bursts && a.ses.rec.valid && a.phase == APP_RUN); }
    /* ---- E) the stock worker is not run for single (s[0]==2) and a retained roll window cannot be re-fetched without the roll state ---- */
    { int32_t st; struct acq_plan pl; struct acq_cfg c = a.ses.cfg; c.mode = 2; CK(acq_roll_fetch_plan(&c, 1, &st, &pl) != 0); c.mode = 1; c.flag_ed = 0; CK(acq_roll_fetch_plan(&c, 1, &st, &pl) != 0); }
    (void)ncap; (void)nwr;
    printf("R21 roll app: %d checks, %d failures\n", checks, fails);
    return fails != 0;
}
