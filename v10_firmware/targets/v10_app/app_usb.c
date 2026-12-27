#include "app_usb.h"
static uint64_t g64(const uint8_t *s, unsigned o) { uint64_t v = 0; for (int i = 7; i >= 0; i--) v = v << 8 | s[o + (unsigned)i]; return v; }
static uint32_t g32(const uint8_t *s, unsigned o) { return (uint32_t)s[o] | (uint32_t)s[o + 1] << 8 | (uint32_t)s[o + 2] << 16 | (uint32_t)s[o + 3] << 24; }
static void copy(uint8_t *d, const uint8_t *s, uint32_t n) { for (uint32_t i = 0; i < n; i++) d[i] = s[i]; }
void app_usb_publish(void *ctx, struct app *a)
{
    struct app_usb *u = (struct app_usb *)ctx; struct dso_snap *s; uint32_t n = 0, nb = 0; const uint8_t *pa, *pb = 0; const uint8_t *im = a->img; unsigned i;
    unsigned fast = a->fi_valid && a->fi_epoch == a->set_epoch && im[0xEF] == 1 && a->ses.rec.interp;
    if (fast) { pa = a->fw.outa; n = FI_COLS; if (im[2] == 1) { pb = a->fw.outb; nb = n; } }   /* R23: resampled columns (display data); published with interp=1, raw export refused by the protocol */
    else {
    pa = acq_session_samples(&a->ses, 0, &n);
    if (!pa || !n || n > SNAP_MAX || !a->st.valid) return;                      /* never export a partial/failed capture: nothing is published */
    if (im[2] == 1) { pb = acq_session_samples(&a->ses, 1, &nb); if (!pb || nb != n) return; }
    }
    if (!(s = dso_snap_begin(&u->snaps))) return;                              /* both slots busy (frozen + streaming): this capture is not exported */
    s->acq_seq = a->ses.rec.seq; s->frames = a->frames; s->set_epoch = a->set_epoch; s->count = n; s->mask = (uint8_t)(pb ? 3u : 1u);
    s->run = im[0]; s->mode = im[0]; s->chmode = im[2]; s->tb_idx = im[0x14]; s->a_vidx = im[0x4A]; s->b_vidx = im[0x8C]; s->a_cpl = im[0x74]; s->b_cpl = im[0xB4];
    s->trig_src = im[0x40]; s->trig_sweep = im[0x41]; s->trig_slope = im[0x42]; s->trig_lvl = im[0x43]; s->sel = im[0x12E]; s->cal_state = a->nvm_cal_state == NVM_CAL_RECORD_UNVERIFIED ? 1u : 0u;
    s->a_vdiv_uv = g32(im, 0x4C); s->b_vdiv_uv = g32(im, 0x90); s->tb_ns = g64(im, 0x18); s->hpos_ps = (int64_t)g64(im, 0x20);
    s->a_pos_uv = (int64_t)g64(im, im[0] ? 0x58 : 0x80); s->b_pos_uv = (int64_t)g64(im, im[0] ? 0x98 : 0xC0);   /* run / stopped position words as in stock_meas */
    s->probe[0] = im[0x75]; s->probe[1] = im[0xB5]; s->roll = a->ses.rec.roll; s->partial = a->ses.rec.partial; s->interp = (uint8_t)fast;
    s->rec_param = a->ses.rec.param; s->rate_hz = g64(im, 0xD0);   /* R1: the same inputs app_dsp_chan passes to dsp_timing_make */
    s->g14 = 0; s->timing = 0;
    if (fast) { s->g14 = 25000u; s->timing = 1; } else
    { uint32_t win = (uint32_t)a->ses.cfg.win_last - (uint32_t)a->ses.cfg.win_first + 1u; if (a->ses.cfg.win_last >= a->ses.cfg.win_first && win) { s->g14 = 25000u * n / win; s->timing = s->partial ? 0u : 1u; } }   /* nominal: window geometry is an inference (R15) */
    for (i = 0; i < 2; i++) {
        const struct app_stock_meas *m = &a->sm[i]; const struct wf_rec *r = i ? &a->wfb : &a->wfa;
        s->m[i].valid = m->valid && a->sm_epoch == a->set_epoch; s->m[i].tim = m->tim; s->m[i].tb_off = m->tb_off; s->m[i].v = m->v; s->m[i].tb = m->tb; s->m[i].fq = m->fq;
        s->stat_max[i] = r->stat_max; s->stat_min[i] = r->stat_min; copy(s->row_lo[i], r->row_lo, SNAP_COLS); copy(s->row_hi[i], r->row_hi, SNAP_COLS);
    }
    s->disp_ok = a->wf_valid && a->wf_epoch == a->set_epoch;
    s->zoom = im[0x145] != 0; s->ztb = im[0x144]; s->zoom_ok = (uint8_t)(s->zoom && a->zoom_valid && a->zoom_epoch == a->set_epoch);
    for (i = 0; i < 2; i++) { const struct wf_rec *zr = i ? &a->zwfb : &a->zwfa; s->zstat_max[i] = zr->stat_max; s->zstat_min[i] = zr->stat_min; copy(s->zrow_lo[i], zr->row_lo, SNAP_COLS); copy(s->zrow_hi[i], zr->row_hi, SNAP_COLS); }
    if (!fast) { copy(s->a, pa, n); if (pb) copy(s->b, pb, n); }                 /* fast: resampled bytes are NOT copied into the raw sample slots */
    dso_snap_commit(&u->snaps);
}
void app_usb_info(void *ctx, struct dso_info *o)
{
    struct app_usb *u = (struct app_usb *)ctx; const struct app *a = u->app; const uint8_t *im = a->img;
    uint8_t *p = (uint8_t *)o; for (unsigned i = 0; i < sizeof *o; i++) p[i] = 0;
    { const struct app_dsp *d = &a->dsp; struct dso_dsp *q = &o->dsp; const uint32_t cur = a->ses.rec.valid && a->wf_valid && a->wf_epoch == a->set_epoch;
      q->cap_valid = (uint8_t)cur; q->cap_id = a->ses.rec.seq;
      q->math_en = d->math_en; q->math_op = d->math_op; q->math_scale = d->math_scale; q->math_pos = d->math_pos; q->math_status = d->math_status; q->math_tim = d->math_tim; q->math_id = d->math_id; q->math_n = d->math_n;
      q->math_current = (uint8_t)(cur && d->math_id == a->ses.rec.seq && d->stamp_epoch == a->set_epoch); q->math_clip = d->math_clip; q->math_div0 = d->math_div0; q->math_near = d->math_near; q->math_range = d->math_range;
      q->math_min = d->math_min; q->math_max = d->math_max; q->math_per_div = app_math_per_div(a);
      q->fft_en = d->fft_en; q->fft_ch = d->fft_ch; q->fft_size = d->fft_size; q->fft_win = d->fft_win; q->fft_dc = d->fft_dc; q->fft_status = d->fft_status; q->fft_tim = d->fft.tim_status; q->fft_n = d->fft.n;
      q->fft_current = (uint8_t)(cur && d->fft.capture_id == a->ses.rec.seq); q->fft_freq_valid = d->fft.freq_valid; q->fft_cal = d->fft.calibrated; q->peak_bin = d->fft.peak_bin; q->peak_frac16 = d->fft.peak_frac16;
      q->fft_id = d->fft.capture_id; q->clip_lo = d->fft.clip_lo; q->clip_hi = d->fft.clip_hi; q->peak_amp_q8 = d->fft.peak_amp_q8; q->fft_runs = d->fft_runs; q->peak_amp_uv = dsp_q8_to_uv(d->fft.peak_amp_q8, d->fft_vdiv_uv);
      q->period_ps = d->fft.period_ps; q->peak_f_mhz = d->fft.peak_f_mhz; q->bin_hz_x1000 = d->fft.bin_hz_x1000; }
    o->nav_avail = (uint8_t)app_nav_state(a);
    o->boot_ms = a->boot_ms; o->key_last = a->key_last; o->pk_req = a->pk_req; o->pk_short = a->pk_short; o->pk_long = a->pk_long; o->bat_valid = a->pw.valid; o->bat_raw = a->pw.raw; o->bat_bar = a->pw.bar; o->bat_low = a->pw.low; o->autooff_due = a->pw.autooff_due; o->idle_s = a->pw.idle_s;
    o->a_probe = im[0x75]; o->b_probe = im[0xB5];
    o->gen_en = a->gen.cfg.enable; o->gen_type = a->gen.cfg.type; o->gen_fault = a->gen.fault; o->gen_out = a->gen.out_state; o->gen_freq01 = a->gen.cfg.freq01; o->gen_duty = a->gen.cfg.duty; o->gen_amp = a->gen.cfg.amp;
    o->phase = (uint8_t)a->phase; o->run = im[0]; o->mode = im[0]; o->chmode = im[2]; o->sel = im[0x12E]; o->tb_idx = im[0x14]; o->a_vidx = im[0x4A]; o->b_vidx = im[0x8C]; o->a_cpl = im[0x74]; o->b_cpl = im[0xB4];
    o->trig_src = im[0x40]; o->trig_sweep = im[0x41]; o->trig_slope = im[0x42]; o->trig_lvl = im[0x43]; o->fe_ready = a->fe_ready; o->cal_state = a->nvm_cal_state == NVM_CAL_RECORD_UNVERIFIED ? 1u : 0u;
    o->auto_st = a->auto_st; o->auto_stage = a->asb.disp; o->auto_iter = a->asb.iter; o->auto_hold = a->auto_hold; o->auto_runs = a->auto_runs; o->auto_err = a->auto_err;
    o->roll = im[0xED] != 0; o->zoom = im[0x145] != 0; o->ztb = im[0x144]; o->limit = im[0xEF] == 2; o->fq_state = a->fq_state; o->fq_cnt = a->fq_cnt; o->fq_gate = a->fq_gate; o->fq_polls = a->fq_polls; o->fq_raw = a->fq_raw; o->interp = im[0xEF] == 1 && a->fi_valid && a->fi_epoch == a->set_epoch; o->link_ok = a->link_ok != 0; o->last_err = a->last_err; o->frames = a->frames; o->faults = a->faults; o->set_epoch = a->set_epoch;
    o->a_vdiv_uv = g32(im, 0x4C); o->b_vdiv_uv = g32(im, 0x90); o->a_pos = (int32_t)g32(im, 0x50); o->b_pos = (int32_t)g32(im, 0x94); o->hpos_ps = (int64_t)g64(im, 0x20); o->tb_ns = g64(im, 0x18);
    o->cur = a->cur; o->cg_ok = app_cursor_geom(a, &o->cg) == 0; o->nav_gen = a->nav_gen; o->nav_stale = a->nav_stale; o->spos_ps = (int64_t)g64(im, 0x28);
}
int app_usb_ctl(void *ctx, unsigned item, int dir)
{
    struct app_usb *u = (struct app_usb *)ctx; int r;
    if (item >= DSO_CTL_COUNT) return DSO_RES_UNSUPPORTED;
    r = app_ctl_adjust(u->app, item, dir);                                      /* identical validated, transactional path as the physical keys (phase/readiness gates inside) */
    return r == 0 ? DSO_RES_OK : r == APP_ERR_CTL_LIMIT ? DSO_RES_LIMIT : r == APP_ERR_GATED ? DSO_RES_GATED : DSO_RES_REFUSED;
}
static int app_usb_rec(void *c, int n, struct dso_rec_info *o)
{
    struct app *a = ((struct app_usb *)c)->app; int e = 0;
    for (unsigned i = 0; i < sizeof *o; i++) ((uint8_t *)o)[i] = 0;
    if (n == -2) app_rec_close(a);
    else if (n >= 0) { if ((e = app_rec_open(a, n))) return e; }
    else if (!a->rv_valid) { if (!a->rec_rd) return SR_ERR_READ; if (a->rec_rd(SR_INDEX_ADDR, a->rwork, SR_INDEX_LEN)) return SR_ERR_READ; if ((e = sr_parse_index(a->rwork, &a->rix))) return e; }
    o->count = a->rix.count; o->cap = a->rix.cap;
    if (a->rv_valid) { const uint8_t *s = a->rv.set; o->open = 1; o->open_n = a->rv_n; o->slot = a->rv_slot; o->tb_idx = s[0x14]; o->chmode = s[2]; o->ef = s[0xEF]; o->win_first = (uint16_t)(s[0xE0] | s[0xE1] << 8); o->win_last = (uint16_t)(s[0xE2] | s[0xE3] << 8); o->a_probe = s[0x75]; o->b_probe = s[0xB5]; }
    return 0;
}
static uint32_t t_write(void *c, const uint8_t *p, uint32_t n) { return cdc_tx(&((struct app_usb *)c)->cdc, p, n); }
static int t_rx(void *c) { return cdc_rx_byte(&((struct app_usb *)c)->cdc); }
static int t_up(void *c) { return cdc_link_up(&((struct app_usb *)c)->cdc); }
static uint32_t t_epoch(void *c) { return cdc_epoch(&((struct app_usb *)c)->cdc); }
int app_usb_init(struct app_usb *u, struct app *a, uint32_t (*now)(void))
{
    struct dso_tx tx; int r; uint8_t *p = (uint8_t *)u;
    for (unsigned i = 0; i < sizeof *u; i++) p[i] = 0;
    u->app = a; dso_snap_init(&u->snaps);
    u->ops.ctx = u; u->ops.info = app_usb_info; u->ops.ctl = app_usb_ctl; u->ops.rec = app_usb_rec;
    tx.ctx = u; tx.write = t_write; tx.rx = t_rx; tx.up = t_up; tx.epoch = t_epoch;
    cdc_init(&u->cdc, &u->mu, now, 3000000u); dso_proto_init(&u->proto, &u->ops, &tx, &u->snaps);
    a->on_capture = app_usb_publish; a->on_capture_ctx = u;
    if ((r = usb_musb_init(&u->mu)) || (r = usb_musb_connect(&u->mu))) { u->usb_err = r; return r; }
    u->active = 1; return 0;
}
void app_usb_service(struct app_usb *u) { if (!u->active) return; cdc_service(&u->cdc); dso_proto_service(&u->proto); cdc_service(&u->cdc); }
