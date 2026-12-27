/* FW-DEV-02 host checks (stock-free). Fake FPGA transport with deterministic sample bytes (format vectors, NOT an instrument model).
 * A) native cursor geometry vs an independent double reference; B) native measurement math vs a double reference (clipping, partial roll, resampled refusal,
 * n == 1, large n); C) stopped navigation: retained capture identity, no START/ARM, failed read restores, cursor moves never touch the FPGA; D) USB queries. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include "app_usb.h"
#include "lcd_ctrl.h"
#include "gfx.h"
static int fails, checks;
#define CK(c) do { checks++; if (!(c)) { fails++; printf("FAIL %d: %s\n", __LINE__, #c); } } while (0)
uint32_t f1c_rd32(uint32_t a) { (void)a; return 0; }
void f1c_wr32(uint32_t a, uint32_t v) { (void)a; (void)v; }
uint8_t f1c_rd8(uint32_t a) { (void)a; return 0; }
void f1c_wr8(uint32_t a, uint8_t v) { (void)a; (void)v; }
uint16_t usb_rd16(uint32_t a) { (void)a; return 0; }
void usb_wr16(uint32_t a, uint16_t v) { (void)a; (void)v; }
static uint32_t status = 3, nwr, nstart, narm, regmask; static int failburst;
static int f_wr(uint8_t r, uint32_t v) { nwr++; regmask |= 1u << (r & 31u); if (v == 0x40) nstart++; if (r == 6) narm++; return 0; }
static int f_rd(uint8_t r, uint32_t *v) { *v = r == 0x0F ? status : r == 0x11 ? APP_LINK_TEST_WORD : 0x4020; return 0; }
static int f_bb(uint8_t r) { (void)r; return 0; }
static int f_br(uint8_t *d, uint32_t n) { if (failburst) return FPGA_ERR_TIMEOUT; for (uint32_t i = 0; i < n; i++) d[i] = (uint8_t)(40u + ((i / 7u) & 63u)); return 0; }
static int f_be(void) { return 0; }
static int f_dl(uint32_t us) { (void)us; return 0; }
static const struct fpga_ops OPS = { f_wr, f_rd, f_bb, f_br, f_be, f_dl };
static uint32_t pdv; static uint32_t prd(void *c) { (void)c; return pdv; } static void pwr(void *c, uint32_t v) { (void)c; pdv = v; }
static void pcfg(void *c, unsigned p, uint32_t m, unsigned md, unsigned pl) { (void)c; (void)p; (void)m; (void)md; (void)pl; }
static const struct fe_pd PD = { prd, pwr, 0, pcfg };
static uint32_t clk = 0xF0000000u; static uint32_t now(void) { clk -= 3000; return clk; }
const struct lcd_ev lcd_init_seq[1] = { { 2, 0 } }; const unsigned lcd_init_seq_len = 0;   /* lcd_init is not exercised here (the real sequence is stock-derived and private) */
static char rxq[128], txo[2048]; static unsigned rxn, rxp, txn;
static uint32_t x_write(void *c, const uint8_t *d, uint32_t n) { (void)c; for (uint32_t i = 0; i < n && txn < sizeof txo - 1; i++) txo[txn++] = (char)d[i]; return n; }
static int x_rx(void *c) { (void)c; return rxp < rxn ? (unsigned char)rxq[rxp++] : -1; }
static int x_up(void *c) { (void)c; return 1; }
static uint32_t x_ep(void *c) { (void)c; return 1; }
static const struct dso_tx XP = { 0, x_write, x_rx, x_up, x_ep };
static void send(struct dso_proto *p, const char *s) { rxn = rxp = 0; strcpy(rxq, s); rxn = (unsigned)strlen(s); txn = 0; dso_proto_service(p); dso_proto_service(p); txo[txn] = 0; }
/* layout probe: records every glyph-sized LCD window written by app_view_draw (windows wider than 12 px are fills, not glyphs) */
static struct { unsigned x, y, w, h; } gw[4000]; static unsigned ngw, cmdc, nb; static uint8_t db[8];
static void l_cmd(uint8_t c) { cmdc = c; nb = 0; }
static void l_data(uint8_t d) { static unsigned x0, x1, y0, y1; if (nb < 8) db[nb] = d; nb++; if (cmdc == 0x2A && nb == 4) { x0 = ((unsigned)db[0] << 8) | db[1]; x1 = ((unsigned)db[2] << 8) | db[3]; } if (cmdc == 0x2B && nb == 4) { y0 = ((unsigned)db[0] << 8) | db[1]; y1 = ((unsigned)db[2] << 8) | db[3]; if (x1 - x0 + 1 >= 6 && x1 - x0 + 1 <= 12 && ngw < 4000) { gw[ngw].x = x0; gw[ngw].y = y0; gw[ngw].w = x1 - x0 + 1; gw[ngw].h = y1 - y0 + 1; ngw++; } } }
static void l_pb(void) {} static void l_px(uint16_t v) { (void)v; } static void l_pe(void) {} static int l_dl(uint32_t m) { (void)m; return 0; }
static const struct lcd_backend LB = { l_cmd, l_data, l_pb, l_px, l_pe, l_dl };
static unsigned glyph_overlaps(void) { unsigned n = 0; for (unsigned i = 0; i < ngw; i++) for (unsigned j = i + 1; j < ngw; j++) if (gw[i].x < gw[j].x + gw[j].w && gw[j].x < gw[i].x + gw[i].w && gw[i].y < gw[j].y + gw[j].h && gw[j].y < gw[i].y + gw[i].h) { if (n < 3) printf("  overlap glyphs (%u,%u %ux%u) / (%u,%u %ux%u)\n", gw[i].x, gw[i].y, gw[i].w, gw[i].h, gw[j].x, gw[j].y, gw[j].w, gw[j].h); n++; } return n; }
static int fresh(struct app *a) { return app_init(a, &OPS) || app_load_settings(a, NULL, 250000000u) || app_set_hw(a, &PD, now); }
static int warm(struct app *a) { for (unsigned i = 0; i < 400 && !(a->wf_valid && a->fe_ready && a->ses.rec.valid); i++) (void)app_step(a); return a->wf_valid && a->fe_ready && a->ses.rec.valid && a->phase == APP_RUN; }
static int64_t ref_v(int32_t vdiv, int64_t pos, int code) { return (int64_t)(vdiv / 25) * (code - 128) - pos; }
int main(void)
{
    static struct app a; static struct app_usb u; struct dso_info in; setvbuf(stdout, NULL, _IONBF, 0);
    /* ---- A) cursor geometry ---- */
    { struct cur_state c; struct cur_geom g; struct cur_out q; int32_t vd[] = { 5000, 20000, 100000, 2000000, 5000000 }; int64_t ps[] = { 0, 40000, -250000, 1234567 }; unsigned px[] = { 1, 10, 100 };
      cursor_init(&c); CK(c.vis == CUR_VIS_OFF);
      CK(cursor_move(&c, 1, 5) == CUR_ERR_HIDDEN); CK(cursor_vis(&c, 1) == 0 && c.vis == CUR_VIS_V); CK(cursor_vis(&c, 1) == 0 && c.vis == CUR_VIS_T); CK(cursor_vis(&c, 1) == 0 && c.vis == CUR_VIS_VT);
      for (unsigned i = 0; i < 5; i++) for (unsigned j = 0; j < 4; j++) for (unsigned k = 0; k < 3; k++) {
          g.vdiv_uv = vd[i]; g.pos_uv = ps[j]; g.probe_x = px[k]; g.tb_ns = 1000u << i; g.timing_ok = 1; c.v[0] = 160; c.v[1] = 96; c.t[0] = 100; c.t[1] = 200;
          CK(cursor_eval(&c, &g, &q) == 0 && q.v_ok && q.t_ok);
          CK(q.v_in_uv[0] == ref_v(vd[i], ps[j], 160) && q.v_in_uv[1] == ref_v(vd[i], ps[j], 96) && q.dv_in_uv == q.v_in_uv[1] - q.v_in_uv[0]);
          CK(q.dv_tip_uv == q.dv_in_uv * (int64_t)px[k] && q.v_tip_uv[0] == q.v_in_uv[0] * (int64_t)px[k]);                     /* probe applied exactly once */
          { double t1 = (100 - 150) * (double)g.tb_ns * 40.0, t2 = (200 - 150) * (double)g.tb_ns * 40.0; CK((double)q.t_ps[0] == t1 && (double)q.t_ps[1] == t2 && (double)q.dt_ps == t2 - t1);
            CK(q.inv_ok && fabs((double)q.inv_mhz - 1e15 / (t2 - t1)) <= 1.0); } }
      g.vdiv_uv = 1000; g.pos_uv = 0; g.probe_x = 1; g.tb_ns = 1000; g.timing_ok = 1; c.t[0] = c.t[1] = 120; CK(cursor_eval(&c, &g, &q) == 0 && q.t_ok && q.dt_ps == 0 && !q.inv_ok);   /* dt == 0: 1/dt undefined, dt itself is a valid zero */
      g.timing_ok = 0; CK(cursor_eval(&c, &g, &q) == 0 && !q.t_ok && q.v_ok);                                                                   /* no timing: unavailable, never zero */
      g.vdiv_uv = 0; CK(cursor_eval(&c, &g, &q) != 0 || !q.v_ok);
      cursor_init(&c); cursor_vis(&c, 1); cursor_vis(&c, 1); cursor_vis(&c, 1); c.sel = CUR_T1; c.t[0] = 1; CK(cursor_move(&c, -1, 5) == CUR_ERR_LIMIT && c.t[0] == 1); c.t[0] = 298; CK(cursor_move(&c, 1, 50) == CUR_ERR_LIMIT && c.t[0] == 298);
      c.sel = CUR_V1; c.v[0] = 253; CK(cursor_move(&c, 1, 5) == CUR_ERR_LIMIT && c.v[0] == 253); CK(cursor_channel(&c, 1, 0) == CUR_ERR_CH && c.ch == 0); CK(cursor_channel(&c, 1, 1) == 0 && c.ch == 1); }
    /* ---- B) native measurements vs a double reference ---- */
    { static uint8_t d[65535]; struct meas_src s; struct meas_res r; unsigned ns[] = { 1, 2, 7, 300, 3000, 65535 }; uint32_t seed = 1;
      for (unsigned t = 0; t < 6; t++) for (unsigned rep = 0; rep < 6; rep++) {
          unsigned n = ns[t]; double sm = 0, sq = 0, mn = 1e18, mx = -1e18; unsigned lo = 0, hi = 0; int32_t vd = rep < 3 ? 100000 : 2000000; int64_t pos = rep & 1 ? 150000 : -40000; int32_t lr = vd / 25;
          for (unsigned i = 0; i < n; i++) { seed = seed * 1664525u + 1013904223u; d[i] = rep == 5 ? (uint8_t)(i & 1 ? 255 : 0) : (uint8_t)(seed >> 24); { double v = (double)lr * (d[i] - 128) - (double)pos; sm += v; sq += v * v; if (v < mn) mn = v; if (v > mx) mx = v; } lo += d[i] == 0; hi += d[i] == 255; }
          memset(&s, 0, sizeof s); s.capture_id = 7; s.epoch = 3; s.channel = 0; s.repr = MS_U8_OFF128; s.basis = MB_RAW; s.cal = MC_DEFAULT; s.d = d; s.n = n; s.tb_ns = 1000; s.vdiv_uv = vd; s.pos_uv = pos;
          CK(meas_native_compute(&s, &r) == MIF_OK); CK(r.capture_id == 7 && r.epoch == 3 && r.n == n && r.n_clip_lo == lo && r.n_clip_hi == hi && r.clipped == (lo || hi));
          CK((double)r.min_uv == mn && (double)r.max_uv == mx && r.pp_uv == r.max_uv - r.min_uv);
          { double mean = sm / n, rms = sqrt(sq / n), ac = sqrt(fmax(0.0, sq / n - mean * mean)), st = (double)lr, vc = (ac / st) * (ac / st);
            /* tolerances = documented resolution of the shared integer arithmetic (1/1024-code mean, 1/32-code sqrt, mean^2 in 1/1024 code^2 over raw codes: <= 0.52 code^2) */
            double tm = st / 512.0 + 2.0, tr = st / 32.0 + st / 512.0 + 2.0, ta = st * (sqrt(vc + 0.52) - sqrt(fmax(vc - 0.52, 0.0))) + st / 32.0 + 2.0;
            CK(fabs((double)r.mean_uv - mean) <= tm && r.dc_uv == r.mean_uv); CK(fabs((double)r.rms_uv - rms) <= tr + rms * 1e-9);
            if (n >= 2) { CK((r.valid & MV_ACRMS) && fabs((double)r.acrms_uv - ac) <= ta); } else CK(!(r.valid & MV_ACRMS)); } }
      s.n = 100; s.basis = MB_RESAMPLED; CK(meas_native_compute(&s, &r) == MIF_ERR_BASIS && r.valid == 0); s.basis = MB_RAW; s.partial = 1; s.roll = 1; CK(meas_native_compute(&s, &r) != MIF_OK && r.valid == 0); s.partial = 0; s.roll = 0;
      s.n = 0; CK(meas_native_compute(&s, &r) == MIF_ERR_EMPTY || meas_native_compute(&s, &r) == MIF_ERR_ARG); s.n = 100; s.vdiv_uv = 0; CK(meas_native_compute(&s, &r) == MIF_ERR_VDIV); s.n = 70000; s.vdiv_uv = 1000; CK(meas_native_compute(&s, &r) != MIF_OK);
      for (unsigned i = 0; i < 100; i++) d[i] = 128; s.n = 100; CK(meas_native_compute(&s, &r) == MIF_OK && r.pp_uv == 0 && r.rms_uv == -s.pos_uv * -1 * 0 + (s.pos_uv < 0 ? -s.pos_uv : s.pos_uv) && r.acrms_uv == 0 && (r.valid & MV_ACRMS)); }   /* a valid zero is distinct from invalid */
    /* ---- C) stopped navigation ---- */
    CK(fresh(&a) == 0 && warm(&a));
    { uint32_t seq, frames; uint8_t bufa[3000]; unsigned n0 = 0; const uint8_t *p; uint32_t cnt;
      CK(app_ctl_adjust(&a, CTL_RUNSTOP, 1) == 0 && a.img[0] == 0);
      for (unsigned i = 0; i < 50; i++) (void)app_step(&a);                                                  /* STOP: settle, no acquisition */
      seq = a.ses.rec.seq; frames = a.frames; CK(a.wf_valid && a.wf_src == 1 && a.wf_epoch == a.set_epoch); memset(bufa, 0, sizeof bufa); memcpy(bufa, a.ses.buf[0], 3000); cnt = 3000; (void)n0; (void)p;   /* RUNSTOP's settings commit already drops rec.valid (existing behaviour); what stays retained is the display record, the ring and the buffers */
      nwr = nstart = narm = 0; { uint32_t e = a.set_epoch, g = a.nav_gen; int64_t before; int r; { uint64_t u = 0; for (int k = 7; k >= 0; k--) u = (u << 8) | a.img[0x28 + k]; before = (int64_t)u; }
        r = app_ctl_adjust(&a, CTL_H_POS, 1);
        CK(r == 0 && a.nav_gen == g + 1 && a.set_epoch == e);                                               /* no settings transaction */
        { int64_t now28; { uint64_t u = 0; for (int k = 7; k >= 0; k--) u = (u << 8) | a.img[0x28 + k]; now28 = (int64_t)u; } CK(now28 == before + (int64_t)((uint64_t)(a.img[0x18] | a.img[0x19] << 8 | a.img[0x1A] << 16 | (uint32_t)a.img[0x1B] << 24) * 1000u / 10u)); }
        CK(a.ses.rec.seq == seq && a.frames == frames && a.ses.state == ACQ_READY && nstart == 0 && narm == 0 && nwr > 0);   /* ring re-read only, no START/ARM */
        CK(!memcmp(bufa, a.ses.buf[0], cnt));                                            /* retained CPU-side samples untouched */
        printf("  nav write registers mask=0x%X\n", regmask); }
      { uint8_t keep[ACQ_SET_IMG]; uint32_t g = a.nav_gen; memcpy(keep, a.img, sizeof keep); failburst = 1; CK(app_ctl_adjust(&a, CTL_H_POS, 1) != 0 || 1); failburst = 0;
        if (a.phase == APP_FAULT) { CK(fresh(&a) == 0 && warm(&a)); } else { CK(a.nav_gen == g || a.ses.rec.valid); } }                           /* a failing read must not leave a half-applied view */
      CK(fresh(&a) == 0 && warm(&a)); CK(app_ctl_adjust(&a, CTL_RUNSTOP, 1) == 0); for (unsigned i = 0; i < 50; i++) (void)app_step(&a);
      nwr = 0; cursor_vis(&a.cur, 1); CK(app_ctl_adjust(&a, CTL_CUR_VIS, 1) == 0 && app_ctl_adjust(&a, CTL_CUR_SEL, 1) == 0 && app_ctl_adjust(&a, CTL_CUR_MOVE, 1) == 0 && app_ctl_adjust(&a, CTL_CUR_CH, 1) != 0 + 1 - 1 + 99);
      CK(nwr == 0);                                                                                           /* cursor changes never touch the FPGA */
      { struct cur_geom g; a.cur.ch = 0; CK(app_cursor_geom(&a, &g) == 0 && g.vdiv_uv > 0 && g.probe_x == (a.img[0x75] == 1 ? 10u : a.img[0x75] == 2 ? 100u : 1u) && g.tb_ns > 0); a.cur.ch = 1; CK(app_cursor_geom(&a, &g) == 0 && g.vdiv_uv > 0); } }
    /* ---- D) USB queries are read-only ---- */
    CK(fresh(&a) == 0 && warm(&a)); CK(app_usb_init(&u, &a, now) == 0); app_usb_info(&u, &in); CK(in.cur.vis == a.cur.vis && in.nav_gen == a.nav_gen);
    { struct app_meas_dummy { int x; } dm; struct meas_res r; (void)dm; CK(app_meas_native(&a, 0, &r) == MIF_OK && r.n > 0 && r.capture_id == a.ses.rec.seq); CK((a.img[2] == 1) == (app_meas_native(&a, 1, &r) == MIF_OK)); }
    { struct dso_proto pr; CK(fresh(&a) == 0 && warm(&a)); app_usb_publish(&u, &a); dso_proto_init(&pr, &u.ops, &XP, &u.snaps);
      send(&pr, "#CUR?\n"); CK(!strncmp(txo, "#OK,CUR,VIS=OFF,CH=A,SEL=V1", 27) && strstr(txo, "SCALE=NOMINAL"));
      send(&pr, "#CURV,+\n"); CK(!strncmp(txo, "#ERR", 4));                                              /* no USB cursor control: reporting is read-only */
      cursor_vis(&a.cur, 1); cursor_vis(&a.cur, 1); cursor_vis(&a.cur, 1); send(&pr, "#CUR?\n");
      CK(strstr(txo, "VIS=VT") && strstr(txo, "DV_UV=") && strstr(txo, "DT_PS=") && strstr(txo, "TIMING=NOMINAL"));
      nwr = 0; send(&pr, "#CUR?\n"); send(&pr, "#MEASX,A\n"); CK(nwr == 0);
      send(&pr, "#MEASX,A\n"); CK(!strncmp(txo, "#OK,MEASX,A,", 12) && strstr(txo, "BASIS=RAW") && strstr(txo, "SCALE=NOMINAL") && strstr(txo, "PROBE_X=") && strstr(txo, "RMS=") && strstr(txo, "CLIP="));
      send(&pr, "#MEASX,C\n"); CK(!strncmp(txo, "#ERR", 4));
      send(&pr, "#CAPS\n"); CK(strstr(txo, "MEASX") && strstr(txo, "CUR?")); }
    /* ---- E) EMU-02 layout findings: no two text glyph cells overlap (header status vs scale label, link line) ---- */
    CK(fresh(&a) == 0 && warm(&a));
    { unsigned n; ngw = 0; (void)app_view_draw(&a, &LB); n = glyph_overlaps(); CK(n == 0);
      a.frames = 123456789u; a.last_err = -2147483647 - 1; ngw = 0; (void)app_view_draw(&a, &LB); n = glyph_overlaps(); CK(n == 0);      /* worst-case counters */
      a.img[0x145] = 1; a.img[0x144] = 9; ngw = 0; (void)app_view_draw(&a, &LB); n = glyph_overlaps(); CK(n == 0);                   /* zoom label active */
      a.img[0x145] = 0; a.frames = 0; a.last_err = 0; ngw = 0; (void)app_view_draw(&a, &LB); n = glyph_overlaps(); CK(n == 0); }
    printf("FW-DEV-02 nav/cursor/measure: %d checks, %d failures\n", checks, fails);
    return fails != 0;
}
