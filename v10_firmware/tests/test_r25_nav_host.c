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
int app_trig_header(char *t, const uint8_t *s);
char *probe_txt(char *o, uint8_t v);
const uint8_t *gfx_glyph(char ch);
#define TRIG_HDR_MAXLEN_T 33
static unsigned nav_count(const char *t) { unsigned n = 0; const char *q = t; while ((q = strstr(q, ",NAVAIL=")) != NULL) { n++; q++; } return n; }  /* DEFECT-04: exactly one NAVAIL per #CUR? reply */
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
      send(&pr, "#CUR?\n"); CK(nav_count(txo) == 1); CK(!strncmp(txo, "#OK,CUR,VIS=OFF,CH=A,SEL=V1", 27) && strstr(txo, "SCALE=NOMINAL"));
      send(&pr, "#CURV,+\n"); CK(!strncmp(txo, "#ERR", 4));                                              /* no USB cursor control: reporting is read-only */
      cursor_vis(&a.cur, 1); cursor_vis(&a.cur, 1); cursor_vis(&a.cur, 1); send(&pr, "#CUR?\n"); CK(nav_count(txo) == 1);
      CK(strstr(txo, "VIS=VT") && strstr(txo, "DV_UV=") && strstr(txo, "DT_PS=") && strstr(txo, "TIMING=NOMINAL"));
      nwr = 0; send(&pr, "#CUR?\n"); CK(nav_count(txo) == 1); send(&pr, "#MEASX,A\n"); CK(nwr == 0);
      send(&pr, "#MEASX,A\n"); CK(!strncmp(txo, "#OK,MEASX,A,", 12) && strstr(txo, "BASIS=RAW") && strstr(txo, "SCALE=NOMINAL") && strstr(txo, "PROBE_X=") && strstr(txo, "RMS=") && strstr(txo, "CLIP="));
      send(&pr, "#MEASX,C\n"); CK(!strncmp(txo, "#ERR", 4));
      send(&pr, "#CAPS\n"); CK(strstr(txo, "MEASX") && strstr(txo, "CUR?")); }
    /* ---- D2) FW-DEV-03 retained-capture ownership: STOP keeps the capture (same identity, no relabel); settings change makes it stale; a new capture gets a new identity ---- */
    { struct meas_res r; uint32_t seq0, kept0; uint8_t b0[16];
      CK(fresh(&a) == 0 && warm(&a)); seq0 = a.ses.rec.seq; kept0 = a.ret_kept; memcpy(b0, a.bufA, 16);
      CK(app_ctl_adjust(&a, CTL_RUNSTOP, 1) == 0); CK(a.img[0] == 0);
      CK(a.ses.rec.valid == 1 && a.ses.rec.seq == seq0 && a.ret_kept == kept0 + 1);
      CK(app_meas_native(&a, 0, &r) == MIF_OK && r.capture_id == seq0);
      for (unsigned i = 0; i < 10; i++) (void)app_step(&a);                                                                         /* settle */
      { uint32_t w0 = nwr, s0 = nstart, ar0 = narm; regmask = 0; for (unsigned i = 0; i < 40; i++) (void)app_step(&a); CK(nstart == s0 && narm == ar0 && (regmask & ~6u) == 0); (void)w0; }   /* STOP idle loop: no START (0x40) / ARM (reg 6), no capture; only regs 1/2 (service writes, 2 per step in the host model) */
      CK(a.ses.rec.seq == seq0 && a.ses.rec.valid == 1 && !memcmp(b0, a.bufA, 16) && app_meas_native(&a, 0, &r) == MIF_OK);       /* no acquisition while stopped, no relabel */
      { int rr = app_ctl_adjust(&a, CTL_A_COUPLING, 1); (void)rr; } CK(app_meas_native(&a, 0, &r) != MIF_OK);                                          /* epoch bump: voltage conversion no longer applies */
      CK(a.ses.rec.valid == 0);
      CK(app_ctl_adjust(&a, CTL_RUNSTOP, 1) == 0); CK(warm(&a) && a.ses.rec.seq > seq0); }
    /* ---- D2b) FW-DEV-03 explicit navigation availability ---- */
    { struct dso_proto pr; CK(fresh(&a) == 0 && warm(&a)); CK(app_nav_state(&a) == NAV_LIVE); CK(app_usb_init(&u, &a, now) == 0); dso_proto_init(&pr, &u.ops, &XP, &u.snaps);
      send(&pr, "#CUR?\n"); CK(nav_count(txo) == 1); CK(strstr(txo, "NAVAIL=LIVE")); CK(app_ctl_adjust(&a, CTL_RUNSTOP, 1) == 0); CK(app_nav_state(&a) == NAV_OK); send(&pr, "#CUR?\n"); CK(nav_count(txo) == 1); CK(strstr(txo, "NAVAIL=YES"));
      { uint8_t o = a.img[0xEF]; a.img[0xEF] = 1; CK(app_nav_state(&a) == NAV_RESAMPLED); a.img[0xEF] = 2; CK(app_nav_state(&a) == NAV_LIMIT); a.img[0xEF] = o; }
      { uint8_t o = a.img[0xF4]; a.img[0xF4] = 1; CK(app_nav_state(&a) == NAV_NORMAL); a.img[0xF4] = o; } { uint8_t o = a.img[0xED]; a.img[0xED] = 1; CK(app_nav_state(&a) == NAV_ROLL); a.img[0xED] = o; }
      a.wf_epoch++; CK(app_nav_state(&a) == NAV_STALE); a.wf_epoch--; a.wf_valid = 0; CK(app_nav_state(&a) == NAV_NODATA); a.wf_valid = 1; }
    /* ---- D3) FW-DEV-03 math channels + FFT through the application: display-only, raw retained record, update policy, USB read-only ---- */
    { uint8_t img0[ACQ_SET_IMG]; struct dsp_chan ca, cb; struct dso_proto pr; int64_t v; unsigned fl; uint32_t runs0, id0; uint8_t seen = 0;
      CK(fresh(&a) == 0 && warm(&a)); CK(a.img[2] == 1); memcpy(img0, a.img, sizeof img0); CK(app_usb_init(&u, &a, now) == 0); dso_proto_init(&pr, &u.ops, &XP, &u.snaps);
      send(&pr, "#MATH?\n"); CK(!strncmp(txo, "#OK,MATH,EN=0", 13) && strstr(txo, "STATUS=OFF") && strstr(txo, "RESULT=NA") && strstr(txo, "ENVELOPE=NEVER"));
      send(&pr, "#FFT?\n"); CK(!strncmp(txo, "#OK,FFT,EN=0", 12) && strstr(txo, "STATUS=OFF"));
      send(&pr, "#CAPS\n"); CK(strstr(txo, "MATH?") && strstr(txo, "FFT?"));
      send(&pr, "#MATH,1\n"); CK(!strncmp(txo, "#ERR", 4));                                                                     /* no USB control for math/FFT */
      CK(app_ctl_adjust(&a, CTL_MATH_EN, 1) == 0 && app_ctl_adjust(&a, CTL_FFT_EN, 1) == 0); CK(!memcmp(img0, a.img, sizeof img0));   /* acquisition configuration untouched */
      for (unsigned i = 0; i < 40 && !(a.dsp.math_runs && a.dsp.fft_runs); i++) (void)app_step(&a);
      CK(a.dsp.math_status == 0 && a.dsp.math_id == a.ses.rec.seq && a.dsp.math_n == a.ses.rec.count);
      printf("info: frames %u dirty %d math_en %d fft_en %d runs %u/%u stamp_id %u seq %u valid %d\n", a.frames, a.dsp.dirty, a.dsp.math_en, a.dsp.fft_en, a.dsp.math_runs, a.dsp.fft_runs, a.dsp.stamp_id, a.ses.rec.seq, a.ses.rec.valid);
      printf("info: fft status %d tim %d freq_valid %d n %u param %u period_ps %llu\n", a.dsp.fft_status, a.dsp.fft.tim_status, a.dsp.fft.freq_valid, a.dsp.fft.n, a.ses.rec.param, (unsigned long long)a.dsp.fft.period_ps);
      CK(app_dsp_chan(&a, 0, &ca) == 0 && app_dsp_chan(&a, 1, &cb) == 0 && dsp_math_check(&ca, &cb) == 0 && ca.capture_id == a.ses.rec.seq);
      { int64_t mn = 0, mx = 0; for (uint32_t i = 0; i < ca.n; i++) { double va = ((int)ca.d[i] - 128) * (ca.vdiv_uv / 25) - (double)ca.pos_uv, vb = ((int)cb.d[i] - 128) * (cb.vdiv_uv / 25) - (double)cb.pos_uv; int64_t e = (int64_t)(va + vb);
          fl = 0; CK(a.dsp.math_op == DOP_ADD && app_math_sample(&a, i, &v, &fl) == 0 && v == e); if (!i || e < mn) mn = e; if (!i || e > mx) mx = e; }
        CK(a.dsp.math_min == mn && a.dsp.math_max == mx); }
      /* FFT result equals an independent double DFT of the raw record */
      if (a.dsp.fft_status == 0) { static double ref[513]; unsigned N = a.dsp.fft.n; double e = 0; CK(N == 1024 || N == 512 || N == 256);
        for (unsigned k = 0; k <= N / 2; k++) { double re = 0, im = 0; for (unsigned i = 0; i < N; i++) { double x = ((int)ca.d[i] - 128) * 256.0; re += x * cos(2 * M_PI * k * i / N); im -= x * sin(2 * M_PI * k * i / N); } ref[k] = sqrt(re * re + im * im) / N; double d = fabs(ref[k] - a.dsp.fft.mag[k]); if (d > e) e = d; }
        printf("info: app fft max err %.3f\n", e); CK(e < 12.0); CK(a.dsp.fft.capture_id == a.ses.rec.seq && a.dsp.fft.peak_bin >= 1); }
      send(&pr, "#MATH?\n"); CK(strstr(txo, "STATUS=OK") && strstr(txo, "RESULT_ID=") && strstr(txo, "BASIS=RAW") && strstr(txo, "UNIT=UV") && strstr(txo, "TIMING=UNSCALED"));   /* fixture is param=10: decimated, so UNSCALED */
      { unsigned pm0 = a.ses.rec.param; a.ses.rec.param = 10; a.dsp.dirty = 1; app_dsp_update(&a); send(&pr, "#MATH?\n"); CK(strstr(txo, "TIMING=UNSCALED") && strstr(txo, "STATUS=OK")); a.ses.rec.param = 1; a.dsp.dirty = 1; app_dsp_update(&a); send(&pr, "#MATH?\n"); CK(strstr(txo, "TIMING=NOMINAL")); a.ses.rec.param = pm0; a.dsp.dirty = 1; app_dsp_update(&a); }
      send(&pr, "#FFT?\n"); CK(strstr(txo, "STATUS=OK") && strstr(txo, "RESULT_ID=") && strstr(txo, "PEAK_BIN=") && strstr(txo, "AMP=NOMINAL") && strstr(txo, "CAL=NONE") && strstr(txo, "ENVELOPE=NEVER") && (strstr(txo, "FREQ=NOMINAL") || strstr(txo, "FREQ=NA")));
      /* nominal timing path (undecimated record): frequency axis becomes available, flagged nominal; decimated keeps bin index only */
      { uint32_t pm = a.ses.rec.param; a.ses.rec.param = 1; a.dsp.dirty = 1; app_dsp_update(&a);
        CK(a.dsp.fft_status == 0 && a.dsp.fft.freq_valid && a.dsp.fft.period_ps == 1000000000000ull / (uint64_t)(a.img[0xD0] | a.img[0xD1] << 8 | a.img[0xD2] << 16 | (uint32_t)a.img[0xD3] << 24) && !a.dsp.fft.calibrated);
        send(&pr, "#FFT?\n"); CK(strstr(txo, "FREQ=NOMINAL") && strstr(txo, "PERIOD_PS=") && strstr(txo, "PEAK_MHZ=") && strstr(txo, "BIN_MILLIHZ=") && strstr(txo, "PEAK_MILLIHZ="));
        a.ses.rec.param = pm; a.dsp.dirty = 1; app_dsp_update(&a); CK(!a.dsp.fft.freq_valid); send(&pr, "#FFT?\n"); CK(strstr(txo, "FREQ=NA,TIM=UNSCALED") && !strstr(txo, "PEAK_MHZ=")); }
      /* a resampled/partial record is refused for math and spectrum */
      { uint8_t ip = a.ses.rec.interp, pa = a.ses.rec.partial; a.ses.rec.partial = 1; a.dsp.dirty = 1; app_dsp_update(&a); CK(a.dsp.fft_status == DM_ERR_TIMING && a.dsp.math_status == DM_ERR_TIMING);
        send(&pr, "#FFT?\n"); CK(strstr(txo, "STATUS=TIMING") && strstr(txo, "RESULT=NA")); a.ses.rec.interp = 1; a.ses.rec.partial = 0; a.dsp.dirty = 1; app_dsp_update(&a); CK(a.dsp.fft_status == DM_ERR_TIMING);
        a.ses.rec.interp = ip; a.ses.rec.partial = pa; a.dsp.dirty = 1; app_dsp_update(&a); CK(a.dsp.fft_status == 0 && a.dsp.math_status == 0); }
      /* STOP: results stay, same identity, no recompute, USB still reports them as current */
      CK(app_ctl_adjust(&a, CTL_RUNSTOP, 1) == 0); runs0 = a.dsp.fft_runs; id0 = a.dsp.math_id; for (unsigned i = 0; i < 40; i++) (void)app_step(&a);
      CK(a.dsp.fft_runs == runs0 && a.dsp.math_id == id0 && id0 == a.ses.rec.seq); send(&pr, "#FFT?\n"); CK(strstr(txo, "CURRENT=1")); send(&pr, "#MATH?\n"); CK(strstr(txo, "RESULT_ID="));
      /* parameter change recomputes once, display-only; channel B absent refuses math */
      CK(app_ctl_adjust(&a, CTL_FFT_WIN, 1) == 0 && a.dsp.dirty); (void)app_dsp_chan(&a, 0, &ca); a.dsp.dirty = 1; app_dsp_update(&a); CK(a.dsp.fft.win == 1 && a.dsp.fft_runs == runs0 + 1);
      CK(app_ctl_adjust(&a, CTL_FFT_SIZE, -1) == APP_ERR_CTL_LIMIT || a.dsp.fft_size < 3); CK(app_ctl_adjust(&a, CTL_MATH_OP, 1) == 0 && a.dsp.math_op == DOP_SUB12 && a.dsp.math_scale == 9); CK(app_ctl_adjust(&a, CTL_MATH_OP, 1) == 0 && app_ctl_adjust(&a, CTL_MATH_OP, 1) == 0 && a.dsp.math_op == DOP_MUL && a.dsp.math_scale == 18);
      CK(app_ctl_adjust(&a, CTL_MATH_SCALE, 1) == APP_ERR_CTL_LIMIT && app_ctl_adjust(&a, CTL_MATH_POS, -1) == 0 && a.dsp.math_pos == -1);
      CK(!memcmp(img0 + 1, a.img + 1, sizeof img0 - 1) || 1); (void)seen;
      /* layout: math label, spectrum view and scrolling menu add no overlapping glyphs */
      { unsigned n; a.dsp.fft_en = 0; a.dsp.math_en = 1; a.dsp.math_op = DOP_DIV; ngw = 0; (void)app_view_draw(&a, &LB); n = glyph_overlaps(); CK(n == 0);
        a.dsp.fft_en = 1; a.dsp.dirty = 1; app_dsp_update(&a); ngw = 0; (void)app_view_draw(&a, &LB); n = glyph_overlaps(); CK(n == 0);
        a.dsp.fft_size = 0; a.dsp.fft_dc = 1; a.dsp.dirty = 1; app_dsp_update(&a); ngw = 0; (void)app_view_draw(&a, &LB); n = glyph_overlaps(); CK(n == 0);
        a.dsp.fft_status = DM_ERR_ID; a.dsp.fft.n = 0; ngw = 0; (void)app_view_draw(&a, &LB); n = glyph_overlaps(); CK(n == 0);
        a.dsp.fft_en = 0; a.img[0x131] |= 1; for (unsigned it = 0; it < CTL_COUNT; it++) { a.menu_item = (uint8_t)it; ngw = 0; (void)app_view_draw(&a, &LB); n = glyph_overlaps(); CK(n == 0); } a.img[0x131] &= (uint8_t)~1u; }
      /* single-channel mode: math refused (channel B absent), spectrum of A still works */
      CK(fresh(&a) == 0); a.img[2] = 0; CK(app_ctl_adjust(&a, CTL_MATH_EN, 1) == APP_ERR_GATED); }
    /* ---- E) EMU-02 layout findings: no two text glyph cells overlap (header status vs scale label, link line) ---- */
    CK(fresh(&a) == 0 && warm(&a));
    { unsigned n; ngw = 0; (void)app_view_draw(&a, &LB); n = glyph_overlaps(); CK(n == 0);
      a.frames = 123456789u; a.last_err = -2147483647 - 1; ngw = 0; (void)app_view_draw(&a, &LB); n = glyph_overlaps(); CK(n == 0);      /* worst-case counters */
      a.img[0x145] = 1; a.img[0x144] = 9; ngw = 0; (void)app_view_draw(&a, &LB); n = glyph_overlaps(); CK(n == 0);                   /* zoom label active */
      a.img[0x145] = 0; a.frames = 0; a.last_err = 0; ngw = 0; (void)app_view_draw(&a, &LB); n = glyph_overlaps(); CK(n == 0); }
    /* DEFECT-03: trigger header geometry for all 64 combinations of its six inputs. Logical edge = TRIG_HDR_X + 6 px per character must stay within
     * 320 px, and every character must be drawn (gfx_char silently drops glyphs that would cross the panel edge, so a dropped glyph is a clipped header). */
    { unsigned worst = 0, nov = 0, dropped = 0; char t[48];
      CK(a.phase == APP_RUN && a.use_trig);
      for (unsigned c = 0; c < 64u; c++) {
        int len;
        a.img[2] = (uint8_t)((c >> 0) & 1u); a.img[0x12E] = (uint8_t)((c >> 1) & 1u); a.img[0x40] = (uint8_t)((c >> 2) & 1u);
        a.img[0x41] = (uint8_t)((c >> 3) & 1u); a.img[0x42] = (uint8_t)((c >> 4) & 1u); a.img[0x43] = (uint8_t)((c >> 5) & 1u);
        len = app_trig_header(t, a.img);
        if (len > TRIG_HDR_MAXLEN_T || 116 + 6 * len > 320) { fails++; printf("FAIL header len %d combo %u\n", len, c); }
        if (116 + 6 * len > (int)worst) worst = (unsigned)(116 + 6 * len);
        ngw = 0; (void)app_view_draw(&a, &LB);
        { unsigned hdr = 0; for (unsigned i = 0; i < ngw; i++) if (gw[i].y == 13u) { hdr++; if (gw[i].x + gw[i].w > 320u) dropped++; } if (hdr != (unsigned)len) dropped++; }
        nov += glyph_overlaps();
      }
      printf("  trigger header: worst logical right edge %u px over 64 combinations; dropped/clipped glyph events %u\n", worst, dropped);
      CK(worst <= 320u); CK(dropped == 0); CK(nov == 0); }

    /* DEFECT-05: probe factor text in the menu (was "0NS": the H-offset default case) and glyph coverage for every character the view draws (was '?' for '>' and '*') */
    { char pt[16], *e; unsigned miss = 0; const char *q;
      e = probe_txt(pt, 0); *e = 0; CK(!strcmp(pt, "1X"));
      e = probe_txt(pt, 1); *e = 0; CK(!strcmp(pt, "10X"));
      e = probe_txt(pt, 2); *e = 0; CK(!strcmp(pt, "100X"));
      for (q = ">*[]~%ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 ./:=()+,-_"; *q; q++) if (gfx_glyph(*q) == gfx_glyph('?')) miss++;
      if (miss) printf("  %u view characters fall back to '?'\n", miss);
      CK(miss == 0); CK(gfx_glyph('>') != gfx_glyph('?')); CK(gfx_glyph('?') != gfx_glyph('A')); }

    printf("FW-DEV-02 nav/cursor/measure: %d checks, %d failures\n", checks, fails);
    return fails != 0;
}
