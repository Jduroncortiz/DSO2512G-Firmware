#include "app.h"
#include "ctl_keys.h"
#include "nor_ro.h"
int app_init(struct app *a, const struct fpga_ops *o)
{
    uint32_t v = 0; int r;
    uint8_t *p = (uint8_t *)a; for (unsigned i = 0; i < sizeof *a; i++) p[i] = 0;
    acq_session_init(&a->ses, o, a->bufA, APP_BUF, a->bufB, APP_BUF);
    a->phase = APP_BOOT; app_gen_reset(a);
    if ((r = acq_cmd_init(o))) { a->phase = APP_FAULT; a->last_err = r; a->faults++; return r; }   /* stock 0x800155D4: fpga_cmd_init (reg1=1) right after SPI init, before settings */
    if ((r = o->reg_write(0x11, APP_LINK_TEST_WORD)) || (r = o->reg_read(0x11, &v))) { a->phase = APP_FAULT; a->last_err = r; a->faults++; return r; }
    a->link_word = v; a->link_ok = (v == APP_LINK_TEST_WORD);
    if (!a->link_ok) { a->phase = APP_FAULT; a->last_err = FPGA_ERR_STATE; a->faults++; return FPGA_ERR_STATE; }
    a->phase = APP_NO_CONFIG;
    return FPGA_OK;
}
int app_set_config(struct app *a, const struct acq_cfg *c, int64_t d0)
{
    if (!a || a->phase == APP_BOOT || a->phase == APP_FAULT) return FPGA_ERR_STATE;
    int r = acq_session_set_cfg(&a->ses, c, d0);
    a->phase = r ? APP_NO_CONFIG : APP_RUN; a->cfg_applied = 1; a->use_trig = 0;   /* R9 path: caller owns hardware configuration, no apply_config here */
    return r;
}
int app_load_settings(struct app *a, const uint8_t *blob, uint32_t clk_w)
{
    int r;
    if (!a || a->phase == APP_BOOT || a->phase == APP_FAULT) return FPGA_ERR_STATE;
    for (unsigned i = 0; i < sizeof a->img; i++) a->img[i] = 0;
    a->ram.clk = clk_w; a->ram.w8 = 0x10000u; a->ram.w12 = 60000u; a->ram.w16 = 20000u; a->ram.w20 = 13u;   /* stock initial RAM words (decompressed RW image) */
    a->img_from_flash = blob ? (uint8_t)acq_settings_load(a->img, blob) : 0;
    if (!a->img_from_flash) acq_settings_defaults(a->img);
    a->wf_valid = 0; a->wf_src = 0; a->wf_err = 0; a->wf_frames = 0; a->roll_steps = 0;
    fe_cal_defaults(a->cal); a->fe_ready = 0; a->fe_err = 0; a->fe_gaps = APP_GAP_WORD_BITS | APP_GAP_SETTLE | APP_GAP_CALIB | APP_GAP_SIGGEN | APP_GAP_ROLL; acq_trig_init(&a->trig); a->use_trig = 1;
    a->clk_w = clk_w; a->cfg_applied = 0; a->phase = APP_NO_CONFIG; a->ses.state = ACQ_NO_CONFIG;
    if ((r = acq_settings_refresh(a->img, &a->ram, &a->notes))) { a->cfg_reason = r; return r; }
    acq_settings_view(a->img, &a->set); a->set.cfg.trig_wrap = a->ram.w8; a->set.rate_from_image = 0;
    if ((r = acq_timebase_word(clk_w, a->set.rate_d, a->set.cfg.chb_enable, &(uint32_t){0}))) { a->cfg_reason = r; return r; }
    if ((r = acq_session_set_cfg(&a->ses, &a->set.cfg, a->set.scale_d0))) { a->cfg_reason = r; return r; }
    a->cfg_reason = 0; a->phase = APP_RUN;
    return FPGA_OK;
}
int app_load_persistent(struct app *a, int (*rd)(uint32_t, uint8_t *, uint32_t), uint32_t clk_w)
{
    uint8_t rec[NVM_CAL_REC], blob[ACQ_SET_BLOB], cal[FE_CAL_SIZE]; int r, rc;
    if (!a || a->phase == APP_BOOT || a->phase == APP_FAULT) return FPGA_ERR_STATE;
    if (!rd) { a->nvm_set_state = APP_NVM_READ_ERROR; a->nvm_cal_state = NVM_CAL_READ_ERROR; a->nvm_err = NOR_RO_ERR_INIT; a->phase = APP_NO_CONFIG; a->cfg_reason = a->nvm_err; return a->nvm_err; }
    a->nvm_set_state = APP_NVM_UNREAD; a->nvm_cal_state = NVM_CAL_UNREAD; a->nvm_err = 0;
    if ((rc = rd(NVM_CAL_FLASH, rec, NVM_CAL_REC)) || (r = rd(ACQ_SET_FLASH, blob, ACQ_SET_BLOB))) {
        a->nvm_set_state = APP_NVM_READ_ERROR; a->nvm_cal_state = NVM_CAL_READ_ERROR; a->nvm_err = rc ? rc : NOR_RO_ERR_XFER;
        a->phase = APP_NO_CONFIG; a->ses.state = ACQ_NO_CONFIG; a->cfg_reason = a->nvm_err; a->fe_ready = 0; return a->nvm_err;
    }
    (void)r;
    r = app_load_settings(a, blob, clk_w);                                   /* resets a->cal to stock defaults and the gap mask */
    a->nvm_set_state = a->img_from_flash ? APP_NVM_FLASH : APP_NVM_DEFAULT_MARKER;
    if (!a->img_from_flash) { a->nvm_cal_state = NVM_CAL_DEFAULT_SETTINGS; return r; }   /* stock: invalid settings -> defaults for settings AND calibration */
    fe_cal_defaults(cal); a->nvm_cal_state = (uint8_t)nvm_cal_load(cal, rec);
    if (a->nvm_cal_state == NVM_CAL_RECORD_UNVERIFIED) { for (unsigned i = 0; i < FE_CAL_SIZE; i++) a->cal[i] = cal[i]; a->fe_gaps = (a->fe_gaps & ~APP_GAP_CALIB) | APP_GAP_CALVER; }
    return r;
}
static uint64_t rd64i(const uint8_t *p) { return (uint64_t)((uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24) | (uint64_t)((uint32_t)p[4] | (uint32_t)p[5] << 8 | (uint32_t)p[6] << 16 | (uint32_t)p[7] << 24) << 32; }
static void stock_meas(struct app *a)
{
    for (unsigned ch = 0; ch < 2; ch++) {
        struct app_stock_meas *m = &a->sm[ch]; uint32_t n = 0; const uint8_t *d = acq_session_samples(&a->ses, ch, &n); const struct wf_rec *r = ch ? &a->wfb : &a->wfa;
        const unsigned vo = ch ? 0x90 : 0x4C, po = ch ? (a->img[0] ? 0x98 : 0xC0) : (a->img[0] ? 0x58 : 0x80), go = ch ? 0xBC : 0x7C;
        m->valid = m->tim = 0;
        if (!d || !n || n > APP_BUF || !a->wf_valid) continue;
        { int32_t vd = (int32_t)(uint32_t)rd64i(a->img + vo); int64_t pos = (int64_t)rd64i(a->img + po); uint16_t g = (uint16_t)(a->img[go] | a->img[go + 1] << 8);
          meas_stock_volts_n(d, n, r->stat_max, r->stat_min, vd, pos, g, &m->v);
          meas_stock_topbase(d, n, m->v.raw_max, m->v.raw_min, r->stat_max, r->stat_min, vd, pos, g, &m->tb);
          { uint32_t win = (uint32_t)a->ses.cfg.win_last - (uint32_t)a->ses.cfg.win_first + 1u;
            if (a->ses.cfg.win_last >= a->ses.cfg.win_first && win) { uint32_t g14 = 25000u * n / win; if (!a->ses.rec.partial) { meas_stock_freq(d, n, m->v.raw_max, m->v.raw_min, r->stat_max, r->stat_min, a->img[1], a->img[0x14], rd64i(a->img + 0x18), g14, &m->fq); m->tim = 1; } } } }
        m->valid = 1;
    }
    a->sm_epoch = a->set_epoch;
}
static void stats(struct app *a)
{
    uint32_t n; const uint8_t *d = acq_session_samples(&a->ses, 0, &n);
    a->st.valid = 0;
    if (!d || !n) return;
    int32_t mn = 128, mx = -128, sum = 0; uint64_t sq = 0;
    for (uint32_t i = 0; i < n; i++) { int32_t v = (int32_t)d[i] - 128; sum += v; sq += (uint64_t)(int64_t)(v * v); if (v > mx) mx = v; if (v < mn) mn = v; }   /* same accumulators as meas_accumulate (S loop) */
    a->st.vmin = mn; a->st.vmax = mx; a->st.sum = sum; a->st.sumsq = sq; a->st.n = n; a->st.valid = 1;
    { int32_t vd = (int32_t)((uint32_t)a->img[0x4C] | (uint32_t)a->img[0x4D] << 8 | (uint32_t)a->img[0x4E] << 16 | (uint32_t)a->img[0x4F] << 24); a->nom.valid = 0; (void)meas_nominal(mn, mx, sum, sq, n, vd, &a->nom); }
    a->td_err = meas_period_duty(d, n, &a->td);
}
int app_set_hw(struct app *a, const struct fe_pd *pd, uint32_t (*now)(void)) { if (!a || !pd || !now) return FPGA_ERR_RANGE; a->pd = pd; a->now = now; return FPGA_OK; }
int app_frontend_apply(struct app *a)
{
    uint32_t v; int r;
    if (!a || a->phase != APP_RUN || !a->pd || !a->ses.ops) return APP_ERR_GATED;
    if (a->img[1] >= 6 && a->img[1] <= 9) return a->fe_err = APP_ERR_GATED;      /* R13: stock 0x80018148-0x80018168 drives shift-word bits 13/22 from s[0x154]/s[0x155] only for s[1] in 6..9: not reconstructed -> refuse (supported modes 1/4/5 never drive them) */
    if (!a->fe_inited) { if ((r = fe_init(&a->fe, a->pd))) return a->fe_err = r; a->fe_inited = 1; }
    if ((r = fe_reg1a_value(a->img, a->cal, &v)) || (r = a->ses.ops->reg_write(0x1A, v))) return a->fe_err = r;
    if ((r = fe_apply(&a->fe, a->pd, a->ses.ops, a->img, a->cal, 0))) return a->fe_err = r;
    if (a->img[2] == 1 && (r = fe_apply(&a->fe, a->pd, a->ses.ops, a->img, a->cal, 1))) return a->fe_err = r;
    a->fe_ready = 1; a->fe_err = 0;
    return FPGA_OK;
}
int app_set_mode(struct app *a, unsigned mode)
{
    if (!a || a->phase != APP_RUN || !a->use_trig || mode > 2) return FPGA_ERR_STATE;
    a->img[0] = (uint8_t)mode; a->img[0xE8] = 1; a->set.cfg.mode = (uint8_t)mode;
    return FPGA_OK;
}
static uint32_t rdw(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
/* R13: display records from the CURRENT valid acquisition. Source choice follows stock 0x80012200/0x800222A0: s[0xEF]==0 && s[0xF4]==0 -> hardware max/min read-out
 * (also used for roll mode, whose partial window s[0xE0]..s[0xE2] only the read-out supports: inference), else decimation of the sample buffers. Any failure clears wf_valid. */
static int build_waveform(struct app *a, int envelope_only)
{
    struct wf_win w; const uint8_t *s = a->img; int r;
    a->wf_valid = 0; a->wf_src = 0; a->wf_err = 0;
    w.first = (uint16_t)(s[0xE0] | s[0xE1] << 8); w.last = (uint16_t)(s[0xE2] | s[0xE3] << 8); w.fm_bits = rdw(s + 0xE4); w.mode = s[0]; w.s1 = s[1]; w.chb = s[2] != 0; w.cal_pass_flag = 0;
    w.voff[0] = (int32_t)rdw(s + 0x88); w.voff[1] = (int32_t)rdw(s + 0xC8);
    if ((r = wf_valid_window(&w))) return a->wf_err = r;
    for (unsigned i = 0; i < sizeof a->wfa; i++) ((uint8_t *)&a->wfa)[i] = ((uint8_t *)&a->wfb)[i] = 0;
    a->wfb.chan = 1;
    if (envelope_only && (s[0xEF] != 0 || s[0xF4] != 0)) return a->wf_err = WF_ERR_ROLLSRC;      /* stock selects the buffer fetch for this timebase: not implemented -> no waveform (never an envelope substitute) */
    if (envelope_only || (s[0xEF] == 0 && s[0xF4] == 0)) {
        if ((r = acq_read_maxmin(&a->ses, a->env0, a->env1))) { a->wf_err = r; a->last_err = r; a->faults++; a->st.valid = 0; if (a->ses.state == ACQ_FAULT) a->phase = APP_FAULT; return r; }
        if ((r = wf_cols_from_maxmin(&w, a->env0, a->env1, &a->wfa, &a->wfb))) return a->wf_err = r;
        a->wf_src = 1;
    } else {
        uint32_t n = 0; const uint8_t *pa = acq_session_samples(&a->ses, 0, &n), *pb = 0;
        w.chb = s[2] == 1;
        if (!pa) return a->wf_err = WF_ERR_RANGE;
        if ((r = wf_cols_from_buffer(&w, pa, n, &a->wfa))) return a->wf_err = r;
        if (w.chb) { pb = acq_session_samples(&a->ses, 1, &n); if (!pb) return a->wf_err = WF_ERR_RANGE; if ((r = wf_cols_from_buffer(&w, pb, n, &a->wfb))) return a->wf_err = r; }
        a->wf_src = 2; w.chb = s[2] != 0;
    }
    wf_rows(&w, &a->wfa); if (w.chb) wf_rows(&w, &a->wfb);
    a->wf_valid = 1; a->wf_frames++; a->wf_epoch = a->set_epoch;
    return FPGA_OK;
}
/* R21 roll display/worker pass. Stock main loop (0x80015848-0x80015A3C): while the roll state machine runs (s[0xEC]!=0, s[0xED]!=0) every expiry of the 50 ms timer 0x8009E864
 * builds the display (0x800121F4 -> envelope read-out 0x80011B34 for s[0xEF]==0 && s[0xF4]==0) and, inside that same pass, the worker 0x8001747C runs when the 200 ms timer
 * 0x8009E870 (auto-restarting 0x80001960) has expired and s[0x12D]==0: one fpga_sample_read per channel from the clamped ring start (no setup, no wait), then the measurement
 * engines. Native: the same nesting. Every transfer must succeed before anything is published; a failure invalidates the capture and faults the application. */
static int roll_service(struct app *a)
{
    int r; uint32_t t = a->now();
    if (!a->t_disp.ticks) { acq_timer_set(&a->t_disp, t, 50000u); acq_timer_set(&a->t_work, t, 200000u); return FPGA_OK; }
    if (!acq_timer_expired(&a->t_disp, t)) return FPGA_OK;
    (void)build_waveform(a, 1); if (a->phase == APP_FAULT) return a->last_err;
    if (!acq_timer_expired(&a->t_work, t) || a->img[0x12D] != 0) return FPGA_OK;
    a->st.valid = 0;
    if ((r = acq_session_roll_fetch(&a->ses))) {
        a->last_err = r; a->faults++; a->wf_valid = 0;
        if (a->ses.state == ACQ_FAULT) a->phase = APP_FAULT;
        return r;
    }
    a->frames++; a->roll_frames++; stats(a);
    if (a->wf_valid) stock_meas(a); else { a->sm[0].valid = a->sm[1].valid = 0; }
    if (a->on_capture) a->on_capture(a->on_capture_ctx, a);
    return FPGA_OK;
}
static int step_trig(struct app *a)
{
    unsigned ev = 0; int r;
    if (!a->fe_ready && (r = app_frontend_apply(a))) return r;                  /* gate: no capture control before the front end is applied */
    if (!a->now) return APP_ERR_GATED;
    r = acq_trig_tick(&a->trig, a->img, &a->set, a->clk_w, a->ses.ops, &a->ses.sh, a->now(), &ev);
    if (r) { a->last_err = r; a->st.valid = 0; if (r != ACQ_TRIG_ERR_ROLL) { a->faults++; a->phase = APP_FAULT; } return r; }
    a->last_ev = ev; a->ses.cfg.ring_head = a->set.cfg.ring_head; a->ses.cfg.mode = a->set.cfg.mode; a->ses.cfg.win_first = a->set.cfg.win_first; a->ses.cfg.win_last = a->set.cfg.win_last; a->ses.cfg.flag_ed = a->set.cfg.flag_ed; a->ses.cfg.flag_ee = a->set.cfg.flag_ee;
    if (ev & ACQ_EV_ROLL) { a->roll_steps++; a->st.valid = 0; }                 /* roll step (stock state 3, 60 ms): window/position updated; samples of the previous step no longer match the window */
    if (a->img[0xED] != 0 && a->img[0xEC] == 3 && a->img[0] != 2) { if ((r = roll_service(a))) return r; }
    if (ev & ACQ_EV_TRIGGERED) {                                                 /* completion reported by the FPGA: read samples, publish only if every transfer succeeded */
        a->wf_valid = 0; r = acq_session_capture(&a->ses);
        if (r) { a->last_err = r; a->faults++; a->st.valid = 0; a->wf_valid = 0; if (a->ses.state == ACQ_FAULT) a->phase = APP_FAULT; return r; }
        a->frames++; stats(a); (void)build_waveform(a, 0); if (a->phase == APP_FAULT) return a->last_err; stock_meas(a);
        if (a->on_capture) a->on_capture(a->on_capture_ctx, a);
    }
    return FPGA_OK;
}
static void kp_service(struct app *a)
{
    if (!a->kp_on || !a->fe_inited || !a->pd || !a->now) return;
    if (!a->ktimer.ticks) acq_timer_set(&a->ktimer, a->now(), 15000u);                              /* 0x80012590: timer 0x801828F8, period 0x3A98 */
    kp_step(&a->kp, &a->fe, a->pd, &a->khw, a->img, acq_timer_expired(&a->ktimer, a->now()));
    uint32_t ev = kp_get_event(&a->kp, a->img);
    if (ev) { a->key_events++; power_activity(&a->pw); a->key_last = ev; app_key_event(a, ev); }
}
void app_set_keys(struct app *a, const struct kp_hw *h) { if (a && h) { a->khw = *h; kp_init(&a->kp); a->ktimer.ticks = 0; a->kp_on = 1; } }
/* Transactional settings change: derive and validate on the live image, restore everything on failure. */
static int ctl_commit(struct app *a, int new_epoch, const uint8_t *simg)
{
    struct acq_settings sset = a->set; struct acq_derive_ram sram = a->ram; struct acq_derive_notes sn = a->notes; uint32_t w, v; int r;
    if ((r = acq_settings_refresh(a->img, &a->ram, &a->notes))) goto fail;
    acq_settings_view(a->img, &a->set); a->set.cfg.trig_wrap = a->ram.w8; a->set.rate_from_image = 0;
    if ((r = acq_timebase_word(a->clk_w, a->set.rate_d, a->set.cfg.chb_enable, &w))) goto fail;
    if ((r = fe_offset_value(a->img, a->cal, 0, &v)) || (r = fe_offset_value(a->img, a->cal, 1, &v))) goto fail;     /* front-end values validated before anything is applied */
    if ((r = acq_session_set_cfg(&a->ses, &a->set.cfg, a->set.scale_d0))) goto fail;
    a->fe_ready = 0; a->cfg_applied = 0; acq_trig_init(&a->trig); a->img[0xEC] = 0; a->st.valid = 0; a->ctl_err = 0;      /* front end re-applied before the next capture */
    if (new_epoch) a->set_epoch++;
    return 0;
fail:
    for (unsigned i = 0; i < ACQ_SET_IMG; i++) a->img[i] = simg[i];
    a->set = sset; a->ram = sram; a->notes = sn; a->ctl_err = r;
    return r;
}
static void hk_nop(void *c) { (void)c; }
static void hk_b17(void *c, int v) { (void)v; ((struct app *)c)->b17_clear++; }              /* stock 0x80012678(0): bit 17 is cleared by the CH-B packer when the front end is re-applied */
static void hk_popup(void *c, int w) { ((struct app *)c)->popup = (uint8_t)w; }
static int64_t g64s(const uint8_t *s, unsigned o) { uint64_t v = 0; for (int i = 7; i >= 0; i--) v = v << 8 | s[o + (unsigned)i]; return (int64_t)v; }
static void p64s(uint8_t *s, unsigned o, int64_t x) { uint64_t v = (uint64_t)x; for (unsigned i = 0; i < 8; i++) s[o + i] = (uint8_t)(v >> (8 * i)); }
static int32_t g32s(const uint8_t *s, unsigned o) { return (int32_t)((uint32_t)s[o] | (uint32_t)s[o + 1] << 8 | (uint32_t)s[o + 2] << 16 | (uint32_t)s[o + 3] << 24); }
static void p32s(uint8_t *s, unsigned o, int32_t x) { for (unsigned i = 0; i < 4; i++) s[o + i] = (uint8_t)((uint32_t)x >> (8 * i)); }
/* stock position keys (handler 0x80013BA0): s[0x50] += step (5, or 1 for the first ten auto-repeat events when s[0x140] == 1); limit 0x80010534; stopped -> s[0x88] follows */
static int pos_adjust(uint8_t *s, int ch, int dir, int fine)
{
    unsigned po = ch ? 0x94u : 0x50u, so = ch ? 0xC8u : 0x88u, vo = ch ? 0x90u : 0x4Cu, uo = ch ? 0x98u : 0x58u; int32_t vdiv = g32s(s, vo); int64_t lim = ctl_pos_limit_uv(vdiv), pu = g64s(s, uo); int32_t step = (fine || s[0x140] == 1) ? 1 : 5;
    if (dir > 0 ? pu >= lim : -lim >= pu) { p32s(s, po, (int32_t)(vdiv ? (dir > 0 ? lim : -lim) * 25 / vdiv : 0)); return APP_ERR_CTL_LIMIT; }   /* stock clamps to the limit and shows "Limit" */
    p32s(s, po, g32s(s, po) + dir * step);
    if (s[0] == 0) p32s(s, so, g32s(s, so) + dir * step);
    return 0;
}
int app_ctl_adjust(struct app *a, unsigned item, int dir)
{
    if (!a || a->phase != APP_RUN || !a->use_trig || (dir != 1 && dir != -1)) return APP_ERR_GATED;
    int r = 0, epoch = 1; uint8_t *s = a->img, old[ACQ_SET_IMG]; struct ctl_hooks hk = { hk_nop, hk_b17, hk_popup, a };
    for (unsigned i = 0; i < ACQ_SET_IMG; i++) old[i] = s[i];
    switch (item) {
    case CTL_RUNSTOP: { uint8_t m = s[0x131]; s[0x131] &= (uint8_t)~1u; ctl_main_key(s, 0xF, &hk); s[0x131] = m; epoch = 0; break; }   /* the stock key is ignored while the menu flag is set; the native menu item is explicit */                                    /* stock 0x80013520 key 0xF (verified equal) */
    case CTL_SINGLE: if (s[1] != 1 || s[0xED]) { r = APP_ERR_GATED; break; } ctl_main_key(s, 3, &hk); epoch = 0; break;   /* key 3: s[0]=2, only in mode 1 and not roll */
    case CTL_TIMEBASE: {                                                                              /* stock keys 0xD / 0xC (0x80014280): index 3..30 with CH-B (2..30 single channel), no zoom */
        int lo = s[2] == 1 ? 3 : 2; int v = (int)s[0x14] + dir; if (v < lo || v > 30) { r = APP_ERR_CTL_LIMIT; break; } s[0x14] = (uint8_t)v; break; }
    case CTL_CHMODE: ctl_main_key(s, 0x85, &hk); break;                                               /* long-press 5: A <-> A+B, timebase floor 3, run, h-pos reset */
    case CTL_CHSEL: if (s[2] != 1) { r = APP_ERR_GATED; break; } { uint8_t m = s[0x131]; s[0x131] &= (uint8_t)~1u; ctl_main_key(s, 5, &hk); s[0x131] = m; } epoch = 0; break;
    case CTL_A_RANGE: case CTL_B_RANGE: { unsigned o = item == CTL_A_RANGE ? 0x4Au : 0x8Cu; int v = (int)s[o] + dir;        /* stock keys 4 / 0xB: only while s[0] != 0, index 4..13 */
        if (s[0] == 0 || v < 4 || v > 13 || (item == CTL_B_RANGE && s[2] != 1)) { r = APP_ERR_CTL_LIMIT; break; } s[o] = (uint8_t)v; break; }
    case CTL_A_POS: r = pos_adjust(s, 0, dir, 0); break;
    case CTL_B_POS: if (s[2] != 1) { r = APP_ERR_GATED; break; } r = pos_adjust(s, 1, dir, 0); break;
    case CTL_A_COUPLING: s[0x74] = s[0x74] == 0 ? 1 : 0; break;                                      /* stock key 0x4A: 0 = DC, 1 = AC (label strings 0x8001C8AC/B4) */
    case CTL_B_COUPLING: if (s[2] != 1) { r = APP_ERR_GATED; break; } s[0xB4] = s[0xB4] == 0 ? 1 : 0; break;
    case CTL_TRIG_SRC: if (s[2] != 1) { r = APP_ERR_GATED; break; } s[0x40] = s[0x40] == 1 ? 0 : 1; break;   /* stock key 0x45: CH1/CH2 (refresh clears it when CH-B is off) */
    case CTL_TRIG_MODE: s[0x41] = s[0x41] == 1 ? 0 : 1; break;                                       /* stock key 0xCE: 1 = "normal", 0 = "Auto" (timeout force-trigger) */
    case CTL_TRIG_SLOPE: s[0x42] = s[0x42] == 1 ? 0 : 1; break;                                      /* stock key 0x4E: 0 = Rise, 1 = Fall (trigger polarity register bit) */
    case CTL_LEVEL_MODE: s[0x43] = s[0x43] == 1 ? 0 : 1; break;                                      /* stock key 0x47: 0 = Auto, 1 = Manual level */
    case CTL_A_PROBE: case CTL_B_PROBE: {                                                            /* stock keys 0x42/0x43: s[0x75]/s[0xB5] cycle 0->1->2->0 (1X/10X/100X); stock consumers are display formatters only (no FPGA/trigger/engine use found): RAM write, no re-derivation */
        unsigned o = item == CTL_A_PROBE ? 0x75u : 0xB5u; if (item == CTL_B_PROBE && s[2] != 1) { r = APP_ERR_GATED; break; }
        s[o] = (uint8_t)(s[o] >= 2 ? 0 : s[o] + 1); return 0; }
    case CTL_H_POS: {                                                                                  /* INDEPENDENT: no stock key writes s[0x20] except resets; units ps (derive: P1 = tb*6000), stock stop/run clamp +-6 divisions */
        uint64_t tb = (uint64_t)g64s(s, 0x18); int64_t U = (int64_t)(tb * 6000u), cur = g64s(s, 0x20) + (int64_t)dir * (int64_t)(tb * 100u);
        if (cur > U || cur < -U) { r = APP_ERR_CTL_LIMIT; break; } p64s(s, 0x20, cur); break; }
    default: return APP_ERR_CTL_LIMIT;
    }
    if (r) { for (unsigned i = 0; i < ACQ_SET_IMG; i++) s[i] = old[i]; a->ctl_err = r; return r; }   /* a refused change leaves the image untouched (stock would clamp and show "Limit") */
    return ctl_commit(a, epoch, old);   /* on failure the image is restored from `old`: no partially applied setting */
}
void app_key_event(struct app *a, uint32_t ev)
{
    int menu = (a->img[0x131] & 1) != 0;
    if (a->gen_page && app_gen_key(a, ev)) return;
    if (menu) {
        switch (ev) {
        case 7: a->gen_page = 1; a->img[0x131] = 0; return;                                         /* stock 0x80021584: key 7 in the menu opens the generator page (s[0x131] ^= 4) */
        case 2: a->img[0x131] = 0; return;                                                          /* stock 0x80005588: menu toggle (s[0x131]) */
        case 9: a->img[0x131] = 0; return;
        case 0x10: a->menu_item = (uint8_t)((a->menu_item + 1) % CTL_COUNT); return;               /* stock: next item (wraps) */
        case 0x11: a->menu_item = (uint8_t)((a->menu_item + CTL_COUNT - 1) % CTL_COUNT); return;
        case 6: (void)app_ctl_adjust(a, a->menu_item, 1); return;                                   /* 6 = value up, 8 = value down (calibration-mode handler 0x8001C1A0 evidence) */
        case 8: (void)app_ctl_adjust(a, a->menu_item, -1); return;
        default: break;
        }
    } else if (ev == 2) { a->img[0x131] = 1; return; }
    if (menu) return;                                                                                 /* stock ignores RUN/STOP and channel select while the menu flag is set; native: no main keys behind the menu */
    switch (ev) {                                                                                    /* main scope keys (0x80013520, 0x80013A48/0x80013F38, 0x80014280, 0x80013BA0, 0x8001C48C) */
    case 0xF: (void)app_ctl_adjust(a, CTL_RUNSTOP, 1); break;
    case 3: (void)app_ctl_adjust(a, CTL_SINGLE, 1); break;
    case 5: (void)app_ctl_adjust(a, CTL_CHSEL, 1); break;
    case 0x85: (void)app_ctl_adjust(a, CTL_CHMODE, 1); break;
    case 0xD: (void)app_ctl_adjust(a, CTL_TIMEBASE, 1); break;
    case 0xC: (void)app_ctl_adjust(a, CTL_TIMEBASE, -1); break;
    case 4: (void)app_ctl_adjust(a, a->img[0x12E] && a->img[2] == 1 ? CTL_B_RANGE : CTL_A_RANGE, 1); break;
    case 0xB: (void)app_ctl_adjust(a, a->img[0x12E] && a->img[2] == 1 ? CTL_B_RANGE : CTL_A_RANGE, -1); break;
    case 0x10: (void)app_ctl_adjust(a, a->img[0x12E] && a->img[2] == 1 ? CTL_B_POS : CTL_A_POS, 1); break;     /* channel routing of the B handler is inferred (I) from the A handler */
    case 0x11: (void)app_ctl_adjust(a, a->img[0x12E] && a->img[2] == 1 ? CTL_B_POS : CTL_A_POS, -1); break;
    case 0x4A: (void)app_ctl_adjust(a, CTL_A_COUPLING, 1); break;
    case 0x4F: (void)app_ctl_adjust(a, CTL_B_COUPLING, 1); break;
    case 0x45: (void)app_ctl_adjust(a, CTL_TRIG_SRC, 1); break;
    case 0xCE: (void)app_ctl_adjust(a, CTL_TRIG_MODE, 1); break;
    case 0x4E: (void)app_ctl_adjust(a, CTL_TRIG_SLOPE, 1); break;
    case 0x47: (void)app_ctl_adjust(a, CTL_LEVEL_MODE, 1); break;
    case 0x42: (void)app_ctl_adjust(a, CTL_A_PROBE, 1); break;                                      /* stock quick-toggle 0x8001C48C (R18) */
    case 0x43: (void)app_ctl_adjust(a, CTL_B_PROBE, 1); break;
    default: break;                                                                                  /* all other codes: UNIDENTIFIED or not implemented (9, 0x42/0x43 probe, 0x49 auto, 0x8D zoom, 0x4B/0x44/0x4C/0x4D, ...) */
    }
}
int app_step(struct app *a)
{
    kp_service(a); app_power_poll(a);
    if (a->phase == APP_RUN && a->use_trig) return step_trig(a);
    if (a->phase != APP_RUN) return a->phase == APP_FAULT ? a->last_err : FPGA_OK;
    int r;
    if (!a->cfg_applied) {                       /* one-time stock apply_config sequence (0x8000F900) before the first capture */
        if ((r = acq_apply_config(a->ses.ops, &a->ses.sh, &a->set, a->clk_w))) { a->last_err = r; a->faults++; return r; }
        a->cfg_applied = 1;
    }
    r = acq_session_capture(&a->ses);
    if (r) { a->last_err = r; a->faults++; a->st.valid = 0; if (a->ses.state == ACQ_FAULT) a->phase = APP_FAULT; return r; }
    a->frames++; stats(a);
    return FPGA_OK;
}
int app_clear_fault(struct app *a)
{
    if (a->phase != APP_FAULT || !a->link_ok) return FPGA_ERR_STATE;
    int r = acq_session_clear_fault(&a->ses);
    if (r == FPGA_ERR_STATE) { a->phase = a->ses.state == ACQ_READY ? APP_RUN : APP_NO_CONFIG; return FPGA_OK; }
    a->phase = APP_RUN; return r;
}
