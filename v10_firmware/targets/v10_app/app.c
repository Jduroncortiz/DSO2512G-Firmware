#include "app.h"
#include "ctl_keys.h"
#include "nor_ro.h"
int app_init(struct app *a, const struct fpga_ops *o)
{
    uint32_t v = 0; int r;
    uint8_t *p = (uint8_t *)a; for (unsigned i = 0; i < sizeof *a; i++) p[i] = 0;
    acq_session_init(&a->ses, o, a->bufA, APP_BUF, a->bufB, APP_BUF); cursor_init(&a->cur);
    a->phase = APP_BOOT; a->fq_state = 3; app_gen_reset(a);
    if ((r = acq_cmd_init(o))) { a->phase = APP_FAULT; a->last_err = r; a->faults++; return r; }   /* stock 0x800155D4: fpga_cmd_init (reg1=1) right after SPI init, before settings */
    if ((r = o->reg_write(0x11, APP_LINK_TEST_WORD)) || (r = o->reg_read(0x11, &v))) { a->phase = APP_FAULT; a->last_err = r; a->faults++; return r; }
    a->link_word = v; a->link_ok = (v == APP_LINK_TEST_WORD);
    if (!a->link_ok) { a->phase = APP_FAULT; a->last_err = FPGA_ERR_STATE; a->faults++; return FPGA_ERR_STATE; }
    /* R25-R1: once the link is verified, drive the generator output-enable (reg 6 bit1) and table-mode (bit2) to their documented disabled values with the shadow's arm bit (0). Bounded: two
     * write attempts. No table access. Before this point the FPGA's own reset state governs the output (U): no register access is made through an unverified link except cmd_init (reg1) and the link
     * word (reg 0x11, which is also the generator duty register: if the FPGA still held an enabled output across a CPU-only reset, its duty would change here). An unacknowledged write leaves
     * out_state UNKNOWN (activation inhibited) and the application in APP_FAULT so that the recovery policy applies. */
    if ((r = gen_force_off(o, &a->ses.sh, &a->gen))) { a->phase = APP_FAULT; a->last_err = r; a->faults++; return r; }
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
static uint32_t rdw(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static uint64_t rd64i(const uint8_t *p) { return (uint64_t)((uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24) | (uint64_t)((uint32_t)p[4] | (uint32_t)p[5] << 8 | (uint32_t)p[6] << 16 | (uint32_t)p[7] << 24) << 32; }
static void stock_meas(struct app *a)
{
    for (unsigned ch = 0; ch < 2; ch++) {
        struct app_stock_meas *m = &a->sm[ch]; uint32_t n = 0; const uint8_t *d = acq_session_samples(&a->ses, ch, &n); const struct wf_rec *r = ch ? &a->wfb : &a->wfa;
        unsigned fast = a->fi_valid && a->fi_epoch == a->set_epoch && a->img[0xEF] == 1;
        if (fast) { d = ch ? (a->img[2] == 1 ? a->fw.outb : 0) : a->fw.outa; n = FI_COLS; }   /* stock ef==1 worker 0x800176B4: engines run on the 300-sample resampled buffer */
        const unsigned vo = ch ? 0x90 : 0x4C, po = ch ? (a->img[0] ? 0x98 : 0xC0) : (a->img[0] ? 0x58 : 0x80), go = ch ? 0xBC : 0x7C;
        m->valid = m->tim = 0; m->interp = (uint8_t)fast; m->tb_off = (uint8_t)((rdw(a->img + (ch ? 0xB8 : 0x78)) & 0x1808u) == 0u);
        if (ch == 1 && rdw(a->img + 0x78) == 0u) continue;             /* R23: stock worker gates the CH-B fetch/measurement on s[0x78] (CH-A item mask), 0x800177A8 */
        if (a->img[0x145]) continue;                                    /* R23: zoom zeroes the measurement-item masks s[0x78]/s[0xB8] (stock 0x8002239C): no measurements while zoomed (inference: engine gating by masks) */
        if (!d || !n || n > APP_BUF || !a->wf_valid) continue;
        { int32_t vd = (int32_t)(uint32_t)rd64i(a->img + vo); int64_t pos = (int64_t)rd64i(a->img + po); uint16_t g = (uint16_t)(a->img[go] | a->img[go + 1] << 8);
          meas_stock_volts_n(d, n, r->stat_max, r->stat_min, vd, pos, g, &m->v);
          if (!m->tb_off) meas_stock_topbase(d, n, m->v.raw_max, m->v.raw_min, r->stat_max, r->stat_min, vd, pos, g, &m->tb);
          { uint32_t win = (uint32_t)a->ses.cfg.win_last - (uint32_t)a->ses.cfg.win_first + 1u;
            if (a->ses.cfg.win_last >= a->ses.cfg.win_first && win) { uint32_t g14 = fast ? 25000u : 25000u * n / win; if (!a->ses.rec.partial) { meas_stock_freq(d, n, m->v.raw_max, m->v.raw_min, r->stat_max, r->stat_min, a->img[1], a->img[0x14], rd64i(a->img + 0x18), g14, &m->fq); m->tim = 1; } } } }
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
    { int32_t vd = (int32_t)((uint32_t)a->img[0x4C] | (uint32_t)a->img[0x4D] << 8 | (uint32_t)a->img[0x4E] << 16 | (uint32_t)a->img[0x4F] << 24); a->nom.valid = 0; (void)meas_nominal_pos(mn, mx, sum, sq, n, vd, (int64_t)rd64i(a->img + (a->img[0] ? 0x58 : 0x80)), &a->nom); }   /* FW-DEV-01 F4: referred to ground like stock 0x80006AD4 (pos = s[0x58] run / s[0x80] stopped) */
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
/* R24: stock normal-sample display source (0x8001C42C -> 0x80010720, s[0xEF]==0): ring re-fetch with the stock decimation parameter, then the SAME column builder as every other buffer source.
 * The fetch does not touch the retained acquisition (rec) and runs only while the session is READY; hardware errors fault the session like every transfer. */
static int norm_cols(struct app *a, const uint8_t *img, struct wf_win *w, struct wf_rec *ra, struct wf_rec *rb)
{
    struct ns_cfg c; struct ns_plan pl; int r; const unsigned chb = img[2] == 1;
    c.s38 = (int64_t)rd64i(img + 0x38); c.head = a->ses.cfg.ring_head; c.size = a->ses.cfg.ring_size; c.chmode = img[2]; c.fm_bits = rdw(img + 0xE4);
    if ((r = ns_plan_make(&c, &pl))) return r;
    if (pl.count > NS_MAX_COUNT) return APP_ERR_ZOOMSRC;                               /* larger than the native buffer: refuse, never truncate */
    if ((r = acq_session_norm_fetch(&a->ses, a->nsbuf[0], (uint32_t)pl.start, pl.count, 0, pl.param))) return r;
    if (chb && (r = acq_session_norm_fetch(&a->ses, a->nsbuf[1], (uint32_t)pl.start, pl.count, 1, pl.param))) return r;
    w->chb = chb;
    if ((r = wf_cols_from_buffer(w, a->nsbuf[0], pl.count, ra))) return r;
    if (chb && (r = wf_cols_from_buffer(w, a->nsbuf[1], pl.count, rb))) return r;
    return 0;
}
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
    if (s[0xEF] == 2) return a->wf_err = APP_ERR_LIMIT;                    /* R24: stock 0x80012200 skips the display record in Limit mode; native publishes NO waveform rather than a stale one */
    if (envelope_only && (s[0xEF] != 0 || s[0xF4] != 0)) return a->wf_err = WF_ERR_ROLLSRC;      /* stock selects the buffer fetch for this timebase: not implemented -> no waveform (never an envelope substitute) */
    if (envelope_only || (s[0xEF] == 0 && s[0xF4] == 0)) {
        if ((r = acq_read_maxmin(&a->ses, a->env0, a->env1))) { a->wf_err = r; a->last_err = r; a->faults++; a->st.valid = 0; if (a->ses.state == ACQ_FAULT) a->phase = APP_FAULT; return r; }
        if ((r = wf_cols_from_maxmin(&w, a->env0, a->env1, &a->wfa, &a->wfb))) return a->wf_err = r;
        a->wf_src = 1;
    } else if (a->fi_valid && a->fi_epoch == a->set_epoch) {      /* R23: stock column builder 0x80007DF8 reads the resampled buffers 0x801EDB80/0x801EF6D8 (300 columns, 1 value per column) */
        w.chb = s[2] == 1;
        if ((r = wf_cols_from_buffer(&w, a->fw.outa, FI_COLS, &a->wfa))) return a->wf_err = r;
        if (w.chb && (r = wf_cols_from_buffer(&w, a->fw.outb, FI_COLS, &a->wfb))) return a->wf_err = r;
        a->wf_src = 3; w.chb = s[2] != 0;
    } else if (s[0xEF] == 0 && s[0xF4] == 1 && s[0xED] == 0 && a->ses.state == ACQ_READY) {      /* R24: stock builder 0x80007DF8 -> 0x8001C42C re-fetches the display window */
        r = norm_cols(a, s, &w, &a->wfa, &a->wfb);
        if (r) { a->wf_err = r; if (a->ses.state == ACQ_FAULT) { a->last_err = r; a->faults++; a->st.valid = 0; a->phase = APP_FAULT; } return r; }
        a->wf_src = 4; w.chb = s[2] != 0;
    } else if (s[0xEF] == 1) {
        return a->wf_err = WF_ERR_ROLLSRC;                       /* fast-timebase configuration without a valid resampled capture: never fall back to the plain sample decimation */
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
/* R23 fast-timebase capture (s[0xEF]==1, stock driver 0x8001331C): ring fetches + resampling in fast_interp.c; the session buffers are NOT used and rec.valid stays 0, so no resampled byte can be
 * mistaken for a raw capture. A transfer error faults the session; a geometry/table refusal publishes nothing (fi_valid=0, fi_err set). */
static int fi_fetch_cb(void *c, uint8_t *dst, uint32_t start, uint32_t count, unsigned chan) { return acq_session_fast_fetch(&((struct app *)c)->ses, dst, start, count, chan); }
static int fast_capture(struct app *a)
{
    struct fi_cfg c; const uint8_t *s = a->img; int r;
    a->fi_valid = 0;
    if ((r = acq_session_fast_begin(&a->ses))) return r;
    c.ns = rdw(s + 0xF0); c.run = s[0] != 0; c.chb = s[2] == 1; c.trig_b = s[0x40] != 0; c.slope = s[0x42]; c.level = (int16_t)(uint16_t)(s[0x48] | s[0x49] << 8); c.level_stop = (int16_t)(uint16_t)(s[0x136] | s[0x137] << 8);
    c.head = a->ses.cfg.ring_head; c.size = a->ses.cfg.ring_size; c.s38 = (int64_t)rd64i(s + 0x38); c.tb64 = (int64_t)rd64i(s + 0x18); c.rate = a->ses.scale_d0; c.clk = a->clk_w;
    r = fi_run(&c, &a->fst, &a->fw, fi_fetch_cb, a);
    if (r == FI_ERR_FETCH) return a->fi_err = r, a->ses.last_err;                          /* session already in FAULT (disarmed) */
    if (r) { acq_session_fast_end(&a->ses, 0); return a->fi_err = r; }
    acq_session_fast_end(&a->ses, 1); a->fi_valid = 1; a->fi_epoch = a->set_epoch; a->fi_runs++; a->fi_err = 0;
    return FPGA_OK;
}
/* R23 zoom second view (stock 0x80022278): re-derive under the zoom timebase s[0x144] (s[0]=0, s[0x150]=1 during the derivation only), then build the second display record from the
 * SAME stored acquisition: envelope read-out when the zoom parameters give s[0xEF]==0 && s[0xF4]==0, resampled path when s[0xEF]==1; the normal-sample source (s[0xF4]==1) is not
 * reconstructed -> APP_ERR_ZOOMSRC. Never display magnification of the main view. Hardware errors fault the session like every other transfer. */
static void zoom_fill_win(struct wf_win *w, const uint8_t *z, uint8_t mode)
{
    w->first = (uint16_t)(z[0xE0] | z[0xE1] << 8); w->last = (uint16_t)(z[0xE2] | z[0xE3] << 8); w->fm_bits = rdw(z + 0xE4); w->mode = mode; w->s1 = z[1]; w->chb = z[2] != 0; w->cal_pass_flag = 0;
    w->voff[0] = (int32_t)rdw(z + 0x88); w->voff[1] = (int32_t)rdw(z + 0xC8);
}
static int build_zoom(struct app *a)
{
    static uint8_t zi[ACQ_SET_IMG]; static struct acq_derive_ram zr; static struct acq_derive_notes zn; static struct acq_settings zs; struct wf_win w; int r; const uint8_t mode = a->img[0];   /* FW-DEV-03: single-threaded scratch (never re-entered, never live across a call to itself) instead of ~0.6 KiB of stack */
    zr = a->ram; zn = a->notes;
    a->zoom_valid = 0; a->zoom_err = 0; a->zoom_src = 0;
    if (a->img[0x145] == 0 || a->img[0xEF] == 2 || a->img[0xED] != 0) return 0;
    if ((uint16_t)(a->img[0xE2] | a->img[0xE3] << 8) >= FI_COLS) return 0;                      /* stock 0x8002229C: s[0xE2] >= 300 -> no second view */
    for (unsigned i = 0; i < ACQ_SET_IMG; i++) zi[i] = a->img[i];
    zi[0x14] = zi[0x144]; zi[0] = 0; zi[0x150] = 1;
    if ((r = acq_settings_refresh(zi, &zr, &zn))) return a->zoom_err = r;
    zi[0] = mode; zi[0x150] = 0;
    acq_settings_view(zi, &zs); zs.cfg.trig_wrap = zr.w8; zs.cfg.mode = mode;
    zoom_fill_win(&w, zi, mode);
    if ((r = wf_valid_window(&w))) return a->zoom_err = r;
    for (unsigned i = 0; i < sizeof a->zwfa; i++) ((uint8_t *)&a->zwfa)[i] = ((uint8_t *)&a->zwfb)[i] = 0;
    a->zwfb.chan = 1;
    if (zi[0xEF] == 0 && zi[0xF4] == 0) {
        if ((r = acq_read_maxmin_cfg(&a->ses, &zs.cfg, a->env0, a->env1))) { a->zoom_err = r; a->last_err = r; a->faults++; if (a->ses.state == ACQ_FAULT) a->phase = APP_FAULT; return r; }
        if ((r = wf_cols_from_maxmin(&w, a->env0, a->env1, &a->zwfa, &a->zwfb))) return a->zoom_err = r;
        a->zoom_src = 1;
    } else if (zi[0xEF] == 1) {
        struct fi_cfg c; struct fi_state fs = a->fst;
        c.ns = rdw(zi + 0xF0); c.run = mode != 0; c.chb = zi[2] == 1; c.trig_b = zi[0x40] != 0; c.slope = zi[0x42]; c.level = (int16_t)(uint16_t)(zi[0x48] | zi[0x49] << 8); c.level_stop = (int16_t)(uint16_t)(zi[0x136] | zi[0x137] << 8);
        c.head = a->ses.cfg.ring_head; c.size = zs.cfg.ring_size; c.s38 = (int64_t)rd64i(zi + 0x38); c.tb64 = (int64_t)rd64i(zi + 0x18); c.rate = zs.scale_d0; c.clk = a->clk_w;
        if ((r = acq_session_fast_begin(&a->ses))) return a->zoom_err = r;
        r = fi_run(&c, &fs, &a->zfw, fi_fetch_cb, a);
        if (r == FI_ERR_FETCH) { a->zoom_err = r; a->last_err = a->ses.last_err; a->faults++; if (a->ses.state == ACQ_FAULT) a->phase = APP_FAULT; return a->zoom_err; }
        acq_session_fast_end(&a->ses, 0);                                               /* restores READY without publishing a capture: the zoom fetch is not an acquisition */
        if (r) return a->zoom_err = r;
        w.chb = zi[2] == 1;
        if ((r = wf_cols_from_buffer(&w, a->zfw.outa, FI_COLS, &a->zwfa))) return a->zoom_err = r;
        if (w.chb && (r = wf_cols_from_buffer(&w, a->zfw.outb, FI_COLS, &a->zwfb))) return a->zoom_err = r;
        a->zoom_src = 3; w.chb = zi[2] != 0;
    } else if (zi[0xEF] == 0 && zi[0xF4] == 1) {                                          /* R24: normal-sample source for the second view */
        r = norm_cols(a, zi, &w, &a->zwfa, &a->zwfb);
        if (r) { a->zoom_err = r; if (a->ses.state == ACQ_FAULT) { a->last_err = r; a->faults++; a->phase = APP_FAULT; } return r; }
        a->zoom_src = 4; w.chb = zi[2] != 0;
    } else return a->zoom_err = APP_ERR_ZOOMSRC;
    wf_rows(&w, &a->zwfa); if (w.chb) wf_rows(&w, &a->zwfb);
    a->zoom_valid = 1; a->zoom_epoch = a->set_epoch; a->zoom_frames++;
    return FPGA_OK;
}
/* R23 zoom key 0x8D (long press of base key 0x0D): stock handler 0x8002239C reconstructed in zoom_auto.c; the refresh it requests (0x8001D714(0xFF)) is the shared settings transaction. */
static int ctl_commit(struct app *a, int new_epoch, const uint8_t *simg);
static void zoom_hk_refresh(void *c, unsigned arg) { (void)arg; ((struct app *)c)->auto_dirty = 2; }      /* marker only: the commit below runs once after the handler returns */
static void zoom_hk_popup(void *c) { ((struct app *)c)->popup = 1; }
int app_zoom_key(struct app *a)
{
    static uint8_t snap[ACQ_SET_IMG]; struct zoom_hooks h; int r;   /* FW-DEV-03: static scratch (single-threaded, not re-entered) */
    if (!a || a->phase != APP_RUN || a->img[1] == 4 || a->auto_st == APP_AUTO_REQUESTED || a->auto_st == APP_AUTO_RUNNING) return APP_ERR_GATED;
    for (unsigned i = 0; i < ACQ_SET_IMG; i++) snap[i] = a->img[i];
    h.refresh = zoom_hk_refresh; h.popup_limit = zoom_hk_popup; h.ctx = a; a->auto_dirty = 0;
    a->zst.tb_idx = a->img[0x14];
    (void)zoom_key(a->img, &a->zst, ZOOM_KEY, &h);
    if (a->auto_dirty != 2) { a->auto_dirty = 0; return 0; }                                    /* declined / popup: image untouched */
    a->auto_dirty = 0; a->zoom_valid = 0;
    if ((r = ctl_commit(a, 1, snap))) { a->zst.saved_pos_a = rdw(snap + 0x78); a->zst.saved_pos_b = rdw(snap + 0xB8); return r; }   /* validation failed: image restored */
    return 0;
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
    a->st.valid = 0; a->ses.roll_skip_b = (uint8_t)((a->img[0x78] | a->img[0x79] | a->img[0x7A] | a->img[0x7B]) == 0);      /* R22: stock worker skips CH-B unless s[0x78] != 0 */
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
void app_set_rec_reader(struct app *a, sr_read_fn rd) { if (a) a->rec_rd = rd; }
int app_rec_open(struct app *a, int n)
{
    uint32_t slot = 0; int e;
    if (!a) return SR_ERR_ARG;
    a->rv_valid = 0;
    if (!a->rec_rd) return a->rv_err = SR_ERR_READ;
    e = sr_load(a->rec_rd, n, &a->rix, &a->rv, &slot, a->rwork);                    /* rv is written only after every check passed; count/cap in rix are informational */
    if (e) return a->rv_err = e;
    a->rv_valid = 1; a->rv_n = (uint32_t)n; a->rv_slot = slot; a->rv_err = 0; return 0;
}
void app_rec_close(struct app *a) { if (a) a->rv_valid = 0; }
void app_freq_poll(struct app *a)
{
    uint32_t v, c, g; uint64_t out;
    if (!a || !a->ses.ops || !a->ses.ops->reg_read || a->img[0] != 1) return;
    a->fq_polls++;
    if (a->ses.ops->reg_read(0x0F, &v)) { a->fq_state = 3; return; }
    if (v & 8u) { a->fq_state = FQ_BUSY; return; }                                          /* stock: bit 3 set -> return 0 */
    if (a->ses.ops->reg_read(0x18, &c) || a->ses.ops->reg_read(0x19, &g)) { a->fq_state = 3; return; }     /* read errors do not fault the acquisition: reads only, report UNAVAILABLE */
    a->fq_cnt = c; a->fq_gate = g; a->fq_state = (uint8_t)fq_convert(c, g, &out); if (a->fq_state == FQ_VALID) a->fq_raw = out;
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
        a->wf_valid = 0;
        if (a->img[0xEF] == 1 && a->img[0xED] == 0) { r = fast_capture(a); a->st.valid = 0; a->nom.valid = 0; a->td_err = -1; }   /* R23: resampled path; native raw-sample statistics are not computed on resampled data */
        else { a->fi_valid = 0; r = acq_session_capture(&a->ses); }
        if (r) { a->last_err = r; a->faults++; a->st.valid = 0; a->wf_valid = 0; if (a->ses.state == ACQ_FAULT) a->phase = APP_FAULT; return r; }
        a->frames++; a->nav_stale = 0; if (!a->fi_valid) stats(a); (void)build_waveform(a, 0); if (a->phase == APP_FAULT) return a->last_err; (void)build_zoom(a); if (a->phase == APP_FAULT) return a->last_err; stock_meas(a); app_freq_poll(a);
        if (a->on_capture) a->on_capture(a->on_capture_ctx, a);
    }
    return FPGA_OK;
}
static void kp_service(struct app *a)
{
    if (!a->kp_on || !a->fe_inited || !a->pd || !a->now) return;
    if (!a->ktimer.ticks) acq_timer_set(&a->ktimer, a->now(), 15000u);                              /* 0x80012590: timer 0x801828F8, period 0x3A98 */
    kp_step(&a->kp, &a->fe, a->pd, &a->khw, a->img, acq_timer_expired(&a->ktimer, a->now()));
    {   /* R24: stock power-key machine 0x8001A1E4 runs from its own 15 ms timer (0x80182904). Native: reads PE11 (read-only, the same sample the keypad uses) and records events. No beeper, no shutdown sequence, no latch, no GPIO write. */
        struct pk_in pi; struct pk_out po;
        if (!a->pktimer.ticks) acq_timer_set(&a->pktimer, a->now(), 15000u);
        pi.tick = (uint8_t)acq_timer_expired(&a->pktimer, a->now()); pi.pe11_a = (a->khw.pe_rd(a->khw.ctx) & 0x800u) ? 1u : 0u; pi.pe11_b = 0; pi.other_key = a->kp.key != 0; pi.s134 = a->img[0x134];
        pk_step(&a->pk, &pi, &po);
        if (pi.tick && a->pk.event) {
            if (a->pk.event == 1) a->pk_short++;
            else { a->pk_long++; a->pk_req = 1; }       /* shutdown REQUEST only (stock would run 0x8001B708/0x8001D6F4/0x80015208; never executed here) */
            a->pk.event = 0; power_activity(&a->pw);   /* I: a key press counts as activity (idle reset site not traced) */
        }
        (void)po;
    }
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
    {   /* FW-DEV-03 retained-capture ownership: set_cfg drops rec.valid because the NEW configuration might read differently. The sample buffers and rec describe the capture that was
         * actually read; they stay owned by that capture while (a) this change does not bump the settings epoch (RUN/STOP, SINGLE, channel select, pan: display/mode only) and (b) every field that
         * determines the buffer contents is identical (read window, multiplier, channel layout, roll flags, scale). A later capture, fast path or fault clears rec.valid itself. */
        struct acq_capture keep = a->ses.rec; struct acq_cfg oc = a->ses.cfg; int64_t od = a->ses.scale_d0;
        if ((r = acq_session_set_cfg(&a->ses, &a->set.cfg, a->set.scale_d0))) goto fail;
        const struct acq_cfg *nc = &a->ses.cfg;
        if (!new_epoch && keep.valid && oc.chb_enable == nc->chb_enable && oc.mult_bits == nc->mult_bits && oc.win_first == nc->win_first && oc.win_last == nc->win_last &&
            oc.flag_ed == nc->flag_ed && oc.flag_ee == nc->flag_ee && od == a->ses.scale_d0 && a->wf_valid && a->wf_epoch == a->set_epoch) { a->ses.rec = keep; a->ret_kept++; }
    }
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
int app_cursor_geom(const struct app *a, struct cur_geom *g)
{
    const unsigned ch = a ? a->cur.ch : 0; uint8_t pv;
    if (!a || !g || !a->wf_valid || (ch == 1 && a->img[2] != 1) || a->img[0xEF] == 2) return -1;
    pv = a->img[ch ? 0xB5 : 0x75];
    g->vdiv_uv = (int32_t)rdw(a->img + (ch ? 0x90 : 0x4C)); g->pos_uv = (int64_t)rd64i(a->img + (ch ? 0x98 : 0x58));    /* live position = where the displayed ground sits (RUN: hardware offset; STOP: display offset follows, I) */
    g->probe_x = pv == 1 ? 10u : pv == 2 ? 100u : 1u; g->tb_ns = rd64i(a->img + 0x18);
    g->timing_ok = (uint8_t)(!a->ses.rec.partial && !(a->img[0xED] && a->img[0xE0]));
    return 0;
}
int app_meas_native(const struct app *a, unsigned ch, struct meas_res *r)
{
    struct meas_src s; uint32_t n = 0; const uint8_t *d;
    if (!a || !r || ch > 1u) return MIF_ERR_ARG;
    r->valid = 0;
    if (ch == 1u && a->img[2] != 1) return MIF_ERR_EMPTY;
    if (!(d = acq_session_samples(&a->ses, ch, &n))) return a->fi_valid ? MIF_ERR_BASIS : MIF_ERR_EMPTY;      /* resampled capture: never measured as raw */
    if (a->wf_epoch != a->set_epoch || !a->wf_valid) return MIF_ERR_STALE;                                    /* settings changed since the capture: the stored voltage conversion no longer applies */
    s.capture_id = a->ses.rec.seq; s.epoch = a->set_epoch; s.channel = (uint8_t)ch; s.repr = MS_U8_OFF128; s.basis = a->ses.rec.interp ? MB_RESAMPLED : MB_RAW;
    s.cal = a->nvm_cal_state == NVM_CAL_RECORD_UNVERIFIED ? MC_RECORD_UNVERIFIED : a->nvm_cal_state == NVM_CAL_DEFAULT_SETTINGS ? MC_DEFAULT : MC_UNKNOWN;
    s.partial = a->ses.rec.partial; s.roll = a->ses.rec.roll; s.d = d; s.n = n; s.tb_ns = rd64i(a->img + 0x18); s.sample_period_ps = 0;      /* sample period is not established (s[0xD0] semantics unverified): no time quantity is derived here */
    s.vdiv_uv = (int32_t)rdw(a->img + (ch ? 0x90 : 0x4C)); s.pos_uv = (int64_t)rd64i(a->img + (a->img[0] ? (ch ? 0x98 : 0x58) : (ch ? 0xC0 : 0x80)));
    return meas_native_compute(&s, r);
}
/* ---- FW-DEV-02 stopped-view navigation (stock STOP path of handler 0x8001425C writes s[0x28]; consumers: derivation T1/T2/X1 -> s[0x30], s[0xE0], s[0xE2], s[0xE4]) ----
 * Stock re-reads the FPGA ring at the new ring start at its normal cadence regardless of RUN/STOP. Native: derive on a trial copy of the state, then rebuild the display with the SAME
 * ring max/min read-out used after every capture (config writes + burst read, no START/ARM, 'acq_read_maxmin_cfg'), and only then commit. The retained capture (session buffers, rec.seq, stats,
 * snapshot identity, set_epoch) is never replaced or invalidated: the displayed window moves, the capture does not. Hardware errors fault the session like every other transfer. */
static int hpos_limit(const uint8_t *s, int64_t *lim)
{
    uint64_t n = rd64i(s + 8), rate = rd64i(s + 0xD0);
    if (n < 100u || n > 0xFFFFFFu || rate == 0u) return -1;                                           /* stock divides unchecked; degenerate geometry is refused natively */
    *lim = (int64_t)((n - 100u) / 2u) * (int64_t)(1000000000000ull / rate); return 0;                 /* ((s8-100)/2 samples) * (1e12/s[0xD0]) ps, Unicorn-equal */
}
int app_nav_state(const struct app *a)
{
    if (!a->wf_valid) return NAV_NODATA;
    if (a->wf_epoch != a->set_epoch) return NAV_STALE;
    if (a->img[0xEF] == 2) return NAV_LIMIT;
    if (a->img[0xEF] == 1) return NAV_RESAMPLED;      /* fast-timebase display = resampled ring fetch (fast_capture): a stopped re-read would need the resampling geometry for the NEW window: not established */
    if (a->img[0xED]) return NAV_ROLL;                /* roll window fills at the acquisition cadence: nothing to navigate */
    if (a->img[0xF4]) return NAV_NORMAL;              /* normal-sample re-fetch needs s[0x38] derived for the new STOP position: derivation not Unicorn-verified (FW-DEV-04) */
    if (a->wf_src != 1 || a->ses.state != ACQ_READY) return NAV_NODATA;
    return a->img[0] ? NAV_LIVE : NAV_OK;
}
static int nav_stop(struct app *a, int64_t new28)
{
    static uint8_t keep[ACQ_SET_IMG]; static struct acq_settings sset; static struct acq_derive_ram sram; static struct acq_derive_notes sn; static struct acq_cfg ocfg; int r;   /* FW-DEV-03: static scratch, valid only inside this call */
    sset = a->set; sram = a->ram; sn = a->notes; ocfg = a->ses.cfg;
    if (a->ses.state != ACQ_READY || !a->wf_valid || a->wf_epoch != a->set_epoch || a->wf_src != 1 || a->img[0xEF] != 0 || a->img[0xF4] != 0 || a->img[0xED] != 0) return APP_ERR_GATED;
    for (unsigned i = 0; i < ACQ_SET_IMG; i++) keep[i] = a->img[i];
    p64s(a->img, 0x28, new28);
    if ((r = acq_settings_refresh(a->img, &a->ram, &a->notes))) goto fail;
    acq_settings_view(a->img, &a->set); a->set.cfg.trig_wrap = a->ram.w8; a->set.rate_from_image = 0;
    a->ses.cfg.ring_tail = a->set.cfg.ring_tail; a->ses.cfg.win_first = a->set.cfg.win_first; a->ses.cfg.win_last = a->set.cfg.win_last; a->ses.cfg.mult_bits = a->set.cfg.mult_bits;
    if (build_waveform(a, 0) || !a->wf_valid) { r = a->wf_err ? a->wf_err : APP_ERR_GATED; goto fail; }
    a->wf_epoch = a->set_epoch; a->nav_gen++; a->nav_stale = 1; a->zoom_valid = 0;                 /* second view (if any) rebuilt from the ring on the next pass */
    if (a->img[0x145]) (void)build_zoom(a);
    return 0;
fail:
    for (unsigned i = 0; i < ACQ_SET_IMG; i++) a->img[i] = keep[i];
    a->set = sset; a->ram = sram; a->notes = sn; a->ses.cfg = ocfg;
    if (a->phase != APP_FAULT) { a->wf_valid = 0; }                                                    /* a failed rebuild never leaves a half-built trace published */
    return r;
}
static int cursor_ctl(struct app *a, unsigned item, int dir)
{
    int r;
    if (a->rv_valid) return APP_ERR_GATED;                                                             /* saved-record viewer owns the screen */
    switch (item) {
    case CTL_CUR_VIS: r = cursor_vis(&a->cur, dir); break;
    case CTL_CUR_SEL: r = cursor_select(&a->cur, dir); break;
    case CTL_CUR_MOVE: r = cursor_move(&a->cur, dir, a->img[0x140] == 1 ? 1u : 5u); break;
    default: r = cursor_channel(&a->cur, dir, a->img[2] == 1); break;
    }
    return r == CUR_OK ? 0 : r == CUR_ERR_LIMIT ? APP_ERR_CTL_LIMIT : APP_ERR_GATED;
}
int app_ctl_adjust(struct app *a, unsigned item, int dir)
{
    if (!a || a->phase != APP_RUN || !a->use_trig || (dir != 1 && dir != -1)) return APP_ERR_GATED;
    if (a->auto_st == APP_AUTO_REQUESTED || a->auto_st == APP_AUTO_RUNNING) return APP_ERR_AUTO_BUSY;
    int r = 0, epoch = 1, zp = 0; static uint8_t old[ACQ_SET_IMG]; uint8_t *s = a->img;   /* FW-DEV-03: static rollback image (one call at a time; app_ctl_adjust is never re-entered) */ struct ctl_hooks hk = { hk_nop, hk_b17, hk_popup, a };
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
    case CTL_H_POS: {                                                                                  /* stock logical keys 6/8 (handler 0x8001425C, Unicorn-equal on 1500 images, FW-DEV-02): RUN/SINGLE key 8 s[0x20] += step, key 6 -= step; STOP inverted (key 8 s[0x28] -= step) (dir +1 = stock key 6, -1 = key 8); zoom active -> the same keys pan s[0x148] instead */
        int64_t cur, st, lim, nv; int sg; unsigned off = s[0] ? 0x20u : 0x28u;
        if (s[0x145]) { r = APP_ERR_GATED; break; }                                                    /* zoom: use CTL_ZPAN (stock: same key, other target) */
        if (s[0] != 0 && s[0xED] != 0) { r = APP_ERR_GATED; break; }                                    /* stock: roll with zoom off ignores the key */
        if (hpos_limit(s, &lim)) { r = APP_ERR_GATED; break; }
        st = (int64_t)(rd64i(s + 0x18) * 1000u) / (s[0x140] == 1 ? 25 : 10);                           /* tb*1000/10 ps (tb*1000/25 while s[0x140]==1) */
        sg = s[0] ? -dir : dir; cur = g64s(s, off); nv = cur + sg * st;
        if (sg > 0 ? !(nv < lim) : !(nv > -lim)) { nv = sg > 0 ? lim : -lim; a->popup = 1; if (nv == cur) { r = APP_ERR_CTL_LIMIT; break; } }   /* stock: clamp + "Limit"; an unchanged value is a refused change */
        if (s[0] == 0) { r = nav_stop(a, nv); if (r) break; return 0; }                                /* stopped view: retained capture, no settings transaction, no re-arm */
        p64s(s, 0x20, nv); break; }
    case CTL_ZPAN: {                                                                                   /* FW-DEV-01/02: stock handler 0x8001425C pans s[0x148] with the same keys in RUN and STOP (Unicorn-equal) */
        int z;
        if (!s[0x145] || s[0] == 2) { r = APP_ERR_GATED; break; }
        z = zoom_pan(s, a->zst.s18_mirror, dir);
        if (z == ZOOM_PAN_NA) { r = APP_ERR_GATED; break; }
        if (z == ZOOM_PAN_LIMIT) { r = APP_ERR_CTL_LIMIT; break; }
        if (s[0] == 0) {                                                                                 /* STOP: no further capture will rebuild the second view -> rebuild it NOW from the retained ring (config writes + read only, never START/ARM) */
            if (a->ses.state != ACQ_READY || a->img[0xED] || a->img[0xEF] != 0 || a->img[0xF4] != 0) { r = APP_ERR_GATED; break; }
            struct acq_capture keep = a->ses.rec;                                                                /* a zoom timebase in the resampled domain borrows the session (fast_begin clears rec.valid); the buffers are untouched, so the retained capture is restored as-is */
            a->zoom_valid = 0; a->nav_gen++; (void)build_zoom(a); if (a->phase == APP_FAULT) return a->last_err;
            if (a->ses.state == ACQ_READY) a->ses.rec = keep;
            return 0; }
        epoch = 0; zp = 1; break; }
    case CTL_CUR_VIS: case CTL_CUR_SEL: case CTL_CUR_MOVE: case CTL_CUR_CH: return cursor_ctl(a, item, dir);
    case CTL_MATH_EN: case CTL_MATH_OP: case CTL_MATH_SCALE: case CTL_MATH_POS: case CTL_FFT_EN: case CTL_FFT_CH: case CTL_FFT_SIZE: case CTL_FFT_WIN: case CTL_FFT_DC: return app_dsp_ctl(a, item, dir);   /* FW-DEV-03: display-only, never touches the settings image */
    default: return APP_ERR_CTL_LIMIT;
    }
    if (r) { for (unsigned i = 0; i < ACQ_SET_IMG; i++) s[i] = old[i]; a->ctl_err = r; return r; }   /* a refused change leaves the image untouched (stock would clamp and show "Limit") */
    r = ctl_commit(a, epoch, old);   /* on failure the image is restored from `old`: no partially applied setting */
    if (!r && zp) a->zoom_valid = 0;   /* FW-DEV-01: second view is stale until the next capture is built with the new offset */
    return r;
}

/* ---- R22 native AUTO setup. Decisions come from auto_setup.c (stock 0x8000577C and its stages, Unicorn-equal); this layer only provides the hardware/timer/settings hooks.
 * Differences from stock (all deliberate, documented in docs/V10_R22_REPORT.md): (1) non-blocking: one stage step per app_step, the blocking 0x8000A8DC(0x64) delay at entry is not
 * reproduced (the stage timers carry the settling), (2) the stock continues into one stage step after cancel/timeout, native stops, (3) a stage step runs only when the front end
 * has been applied (fe_ready) and, where the stock reads the display records (timebase stages, finish), only when the records belong to a capture of the CURRENT settings,
 * (4) every step is transactional (derive + validate before anything is applied; failure restores the pre-step image), (5) hardware transfer errors fault the application. */
static int ah_sel(void *c, unsigned ch) { struct app *a = c; int r = acq_sel_ch(a->ses.ops, &a->ses.sh, ch); if (r) a->auto_err = r; return r; }
static int ah_ext(void *c, uint8_t *hi, uint8_t *lo) { struct app *a = c; uint32_t v = 0; int r = a->ses.ops->reg_read(0x12, &v); if (r) { a->auto_err = r; return r; } *hi = (uint8_t)(v >> 8); *lo = (uint8_t)v; return 0; }
static int ah_ctr(void *c, uint32_t *v) { struct app *a = c; int r = a->ses.ops->reg_read(0x14, v); if (r) a->auto_err = r; return r; }
static int ah_trg(void *c) { struct app *a = c; int r = acq_write_trigger(a->ses.ops, a->img[0x42], a->img[0x40], (int16_t)(a->img[0x48] | a->img[0x49] << 8)); if (r) a->auto_err = r; return r; }
static void ah_ts(void *c, unsigned id, uint32_t u) { struct app *a = c; acq_timer_set(&a->at[id & 3], a->now(), u); }
static int ah_te(void *c, unsigned id) { struct app *a = c; return acq_timer_expired(&a->at[id & 3], a->now()); }
static void ah_rf(void *c, unsigned x) { (void)x; ((struct app *)c)->auto_dirty = 1; }
static void ah_rec(void *c, unsigned ch, uint8_t *b4, uint8_t *b5) { struct app *a = c; const struct wf_rec *r = ch ? &a->wfb : &a->wfa; *b4 = r->stat_max; *b5 = r->stat_min; }
static void ah_ev(void *c, unsigned ev) { ((struct app *)c)->auto_ev = (uint8_t)ev; }
static int auto_fresh(const struct app *a) { return a->wf_valid && a->wf_epoch == a->set_epoch; }
static void auto_hooks(struct auto_hooks *h, struct app *a)
{
    h->sel_ch = ah_sel; h->ext_read = ah_ext; h->counter_read = ah_ctr; h->set_trigger = ah_trg; h->timer_set = ah_ts; h->timer_expired = ah_te; h->refresh = ah_rf; h->rec_bytes = ah_rec; h->event = ah_ev; h->ctx = a;
}
static void auto_end_mode(struct app *a, const uint8_t *snap)
{
    if (a->img[1] == 4) { static uint8_t cur[ACQ_SET_IMG]; (void)snap; a->img[1] = 1; a->img[0x142] = 0; for (unsigned i = 0; i < ACQ_SET_IMG; i++) cur[i] = a->img[i]; (void)ctl_commit(a, 1, cur); }
}
static void auto_fail(struct app *a, int r, int hw)
{
    a->auto_err = r; a->auto_st = APP_AUTO_FAILED;
    if (hw) { a->last_err = r; a->faults++; a->phase = APP_FAULT; a->st.valid = 0; a->img[1] = 1; a->img[0x142] = 0; a->fe_ready = 0; a->cfg_applied = 0; acq_trig_init(&a->trig); a->img[0xEC] = 0; }   /* hardware state is NOT rolled back */
}
static void auto_step(struct app *a, uint32_t key)
{
    struct auto_hooks h; static uint8_t snap[ACQ_SET_IMG]; struct auto_sb sb0 = a->asb; int r;
    for (unsigned i = 0; i < ACQ_SET_IMG; i++) snap[i] = a->img[i];
    a->auto_dirty = 0; a->auto_ev = 0; a->auto_err = 0; auto_hooks(&h, a);
    r = auto_key(a->img, &a->asb, key, &a->zst, &h);
    if (r < 0 || a->auto_err) {
        int hw = a->auto_err != 0, e = a->auto_err ? a->auto_err : r;
        for (unsigned i = 0; i < ACQ_SET_IMG; i++) a->img[i] = snap[i];
        a->asb = sb0; auto_fail(a, e, hw); if (!hw) auto_end_mode(a, snap); return;
    }
    if (a->img[1] != snap[1] || a->auto_dirty) {
        int diff = 0; for (unsigned i = 0; i < ACQ_SET_IMG; i++) if (a->img[i] != snap[i]) { diff = 1; break; }
        if (diff && (r = ctl_commit(a, 1, snap))) { a->asb = sb0; auto_fail(a, r, 0); auto_end_mode(a, snap); return; }       /* validation failed: image restored, nothing applied */
    }
    switch (a->auto_ev) {
    case AUTO_EV_STARTED: a->auto_st = APP_AUTO_RUNNING; break;
    case AUTO_EV_DONE: a->auto_runs++; a->auto_st = (a->asb.flag[0] && (a->img[2] != 1 || a->asb.flag[1])) ? APP_AUTO_NO_SIGNAL : APP_AUTO_DONE; break;
    case AUTO_EV_TIMEOUT: a->auto_st = APP_AUTO_TIMEOUT; break;
    case AUTO_EV_CANCELLED: a->auto_st = APP_AUTO_CANCELLED; break;
    default: break;
    }
}
int app_auto_request(struct app *a, int hold)
{
    if (!a || a->phase != APP_RUN || !a->use_trig || !a->now) return APP_ERR_GATED;
    if (a->auto_st == APP_AUTO_REQUESTED || a->auto_st == APP_AUTO_RUNNING) return APP_ERR_AUTO_BUSY;
    if (a->img[1] != 1 || (a->img[0x131] & 1) || a->img[0x145]) { a->auto_st = APP_AUTO_REFUSED; return APP_ERR_AUTO_NOT_READY; }      /* native has no zoom state: AUTO refuses while s[0x145] is set */
    a->auto_st = APP_AUTO_REQUESTED; a->auto_hold = hold ? 1 : 0; a->auto_cancel = 0; a->auto_err = 0;
    acq_timer_set(&a->at[AUTO_TMR_TOTAL], a->now(), AUTO_TOTAL_UNITS);       /* bounds the wait for readiness with the stock AUTO total time (8 s) */
    return 0;
}
int app_auto_cancel(struct app *a)
{
    if (!a) return APP_ERR_GATED;
    if (a->auto_st != APP_AUTO_REQUESTED && a->auto_st != APP_AUTO_RUNNING) return APP_ERR_GATED;
    a->auto_cancel = 1; return 0;
}
void app_auto_service(struct app *a)
{
    if (!a || (a->auto_st != APP_AUTO_REQUESTED && a->auto_st != APP_AUTO_RUNNING)) return;
    if (a->phase != APP_RUN || !a->now) { a->auto_st = APP_AUTO_FAILED; if (a->img[1] == 4) a->img[1] = 1; a->img[0x142] = 0; return; }
    if (a->auto_st == APP_AUTO_REQUESTED) {
        if (a->auto_cancel) { a->auto_cancel = 0; a->auto_st = APP_AUTO_CANCELLED; return; }
        if (acq_timer_expired(&a->at[AUTO_TMR_TOTAL], a->now())) { a->auto_st = APP_AUTO_REFUSED; return; }
        if (a->img[1] != 1 || !a->fe_ready || !auto_fresh(a)) return;     /* hardware ready and a valid capture of the current settings are required to start */
        a->asb.init_tb = (uint8_t)a->ram.w20;                            /* stock byte 0x8009E30C = derivation word w20 (13, or 12 with s[0x41]==1 && s[0xED]==0 && s[0xF9]==0): the AUTO start timebase index */
        auto_step(a, a->auto_hold ? AUTO_KEY_START_HOLD : AUTO_KEY_START); return;
    }
    if (a->img[1] != 4) { a->auto_st = APP_AUTO_FAILED; a->auto_err = APP_ERR_CTL_LIMIT; return; }
    if (a->auto_cancel) { a->auto_cancel = 0; auto_step(a, AUTO_KEY_CANCEL); return; }
    if (!a->fe_ready) return;                                              /* front end must be (re)applied before the next stage reads reg 0x12 */
    if ((a->asb.disp == AUTO_ST_TBA || a->asb.disp == AUTO_ST_TBB || a->asb.disp == AUTO_ST_FINISH) && !auto_fresh(a)) {
        if (a->at[AUTO_TMR_TOTAL].ticks && !a->img[0x142] && acq_timer_expired(&a->at[AUTO_TMR_TOTAL], a->now())) auto_step(a, 0);   /* total time exhausted without a fresh capture: stock timeout path */
        return;
    }
    auto_step(a, 0);
}
void app_key_event(struct app *a, uint32_t ev)
{
    if (a->auto_st == APP_AUTO_REQUESTED || a->auto_st == APP_AUTO_RUNNING) { if (ev == AUTO_KEY_CANCEL) (void)app_auto_cancel(a); return; }   /* stock: cancel key 0x0F; all other keys are ignored while AUTO runs (native choice, inferred) */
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
    case AUTO_KEY_START: (void)app_auto_request(a, 0); break;                                        /* R22: stock AUTO key code 0x0A (dispatcher 0x8000577C) */
    case AUTO_KEY_START_HOLD: (void)app_auto_request(a, 1); break;                                   /* long press 0x8A: repeating AUTO until the next key (s[0x142]) */
    case 3: (void)app_ctl_adjust(a, CTL_SINGLE, 1); break;
    case 5: (void)app_ctl_adjust(a, CTL_CHSEL, 1); break;
    case 0x85: (void)app_ctl_adjust(a, CTL_CHMODE, 1); break;
    case 0xD: (void)app_ctl_adjust(a, CTL_TIMEBASE, 1); break;
    case ZOOM_KEY: (void)app_zoom_key(a); break;                                                      /* R23: stock key code 0x8D = long press of base key 0x0D (physical label unidentified) */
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
    if (a->phase == APP_RUN && a->use_trig) { int r0 = step_trig(a); if (r0) { if (a->auto_st == APP_AUTO_REQUESTED || a->auto_st == APP_AUTO_RUNNING) { a->auto_st = APP_AUTO_FAILED; a->auto_err = r0; if (a->img[1] == 4) a->img[1] = 1; a->img[0x142] = 0; } return r0; } app_auto_service(a); app_dsp_update(a); return 0; }
    if (a->phase != APP_RUN) return a->phase == APP_FAULT ? a->last_err : FPGA_OK;
    int r;
    if (!a->cfg_applied) {                       /* one-time stock apply_config sequence (0x8000F900) before the first capture */
        if ((r = acq_apply_config(a->ses.ops, &a->ses.sh, &a->set, a->clk_w))) { a->last_err = r; a->faults++; return r; }
        a->cfg_applied = 1;
    }
    r = acq_session_capture(&a->ses);
    if (r) { a->last_err = r; a->faults++; a->st.valid = 0; if (a->ses.state == ACQ_FAULT) a->phase = APP_FAULT; return r; }
    a->frames++; stats(a); app_dsp_update(a);
    return FPGA_OK;
}
/* Recovery contract (R25-R1). acq_session_clear_fault() has exactly two reachable results for a non-NULL session: FPGA_OK (state was ACQ_FAULT, now ACQ_READY) and FPGA_ERR_STATE
 * (state was not ACQ_FAULT). Any other value is treated as a failed recovery (fail closed). The function never reports "ready": on success it only clears the fault latch and SCHEDULES re-initialisation
 * - front end (fe_ready=0, re-applied by step_trig before any capture control), settings apply sequence (cfg_applied=0), trigger state, display validity - and bumps the settings epoch so the
 * retained capture and its measurements are shown as stale ("OLD SETTINGS") and can never be taken for fresh data. Hardware state after a failed transfer is NOT rolled back (it is unknown).
 * The generator is forced off during recovery (bounded), because its hardware state is unconfirmed after a fault. Returns FPGA_OK only when the application is again in APP_RUN with a READY session. */
int app_clear_fault(struct app *a)
{
    int r;
    if (!a || a->phase != APP_FAULT || !a->link_ok) return FPGA_ERR_STATE;
    r = acq_session_clear_fault(&a->ses);
    if (r != FPGA_OK && r != FPGA_ERR_STATE) { a->last_err = r; return r; }              /* unreachable today; fail closed if the session contract ever grows */
    if (a->ses.state != ACQ_READY && a->ses.state != ACQ_NO_CONFIG) return FPGA_ERR_STATE;   /* e.g. ACQ_CAPTURING left behind: still faulted */
    if (a->ses.ops && (a->gen.cfg.enable || a->gen.out_state == GEN_OUT_ON || a->gen.out_state == GEN_OUT_UNKNOWN)) {
        r = gen_recover(a->ses.ops, &a->ses.sh, &a->gen);                                /* success clears the generator latch; failure leaves UNKNOWN (activation inhibited) */
        if (r) a->last_err = r;                                                          /* acquisition recovery proceeds; the generator stays inhibited */
    }
    a->fe_ready = 0; a->cfg_applied = 0; acq_trig_init(&a->trig); a->img[0xEC] = 0; a->st.valid = 0; a->set_epoch++;
    if (a->ses.state == ACQ_NO_CONFIG) { a->phase = APP_NO_CONFIG; return ACQ_ERR_NOCFG; }
    a->phase = APP_RUN; return FPGA_OK;
}
