#include "app.h"
#include "nor_ro.h"
int app_init(struct app *a, const struct fpga_ops *o)
{
    uint32_t v = 0; int r;
    uint8_t *p = (uint8_t *)a; for (unsigned i = 0; i < sizeof *a; i++) p[i] = 0;
    acq_session_init(&a->ses, o, a->bufA, APP_BUF, a->bufB, APP_BUF);
    a->phase = APP_BOOT;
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
static int step_trig(struct app *a)
{
    unsigned ev = 0; int r;
    if (!a->fe_ready && (r = app_frontend_apply(a))) return r;                  /* gate: no capture control before the front end is applied */
    if (!a->now) return APP_ERR_GATED;
    r = acq_trig_tick(&a->trig, a->img, &a->set, a->clk_w, a->ses.ops, &a->ses.sh, a->now(), &ev);
    if (r) { a->last_err = r; a->st.valid = 0; if (r != ACQ_TRIG_ERR_ROLL) { a->faults++; a->phase = APP_FAULT; } return r; }
    a->last_ev = ev; a->ses.cfg.ring_head = a->set.cfg.ring_head; a->ses.cfg.mode = a->set.cfg.mode; a->ses.cfg.win_first = a->set.cfg.win_first; a->ses.cfg.win_last = a->set.cfg.win_last;
    if (ev & ACQ_EV_ROLL) { a->roll_steps++; a->st.valid = 0; (void)build_waveform(a, 1); if (a->phase == APP_FAULT) return a->last_err; }   /* roll: window/position follow stock (verified); the sample read-out is the max/min envelope over s[0xE0]..s[0xE2] (inference I) */
    if (ev & ACQ_EV_TRIGGERED) {                                                 /* completion reported by the FPGA: read samples, publish only if every transfer succeeded */
        a->wf_valid = 0; r = acq_session_capture(&a->ses);
        if (r) { a->last_err = r; a->faults++; a->st.valid = 0; a->wf_valid = 0; if (a->ses.state == ACQ_FAULT) a->phase = APP_FAULT; return r; }
        a->frames++; stats(a); (void)build_waveform(a, 0); if (a->phase == APP_FAULT) return a->last_err;
    }
    return FPGA_OK;
}
static void kp_service(struct app *a)
{
    if (!a->kp_on || !a->fe_inited || !a->pd || !a->now) return;
    if (!a->ktimer.ticks) acq_timer_set(&a->ktimer, a->now(), 15000u);                              /* 0x80012590: timer 0x801828F8, period 0x3A98 */
    kp_step(&a->kp, &a->fe, a->pd, &a->khw, a->img, acq_timer_expired(&a->ktimer, a->now()));
    uint32_t ev = kp_get_event(&a->kp, a->img);
    if (ev) { a->key_events++; a->key_last = ev; app_key_event(a, ev); }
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
static int bump(uint8_t *p, int dir, unsigned lo, unsigned hi) { int v = (int)*p + dir; if (v < (int)lo || v > (int)hi) return APP_ERR_CTL_LIMIT; *p = (uint8_t)v; return 0; }
int app_ctl_adjust(struct app *a, unsigned item, int dir)
{
    if (!a || a->phase != APP_RUN || !a->use_trig || (dir != 1 && dir != -1)) return APP_ERR_GATED;
    int r = 0, epoch = 1; uint8_t *s = a->img, old[ACQ_SET_IMG];
    for (unsigned i = 0; i < ACQ_SET_IMG; i++) old[i] = s[i];
    switch (item) {
    case CTL_RUNSTOP: s[0] = s[0] ? 0 : 1; epoch = 0; break;                                      /* s[0]: stock run flag (R12 state machine) */
    case CTL_TIMEBASE: r = bump(&s[0x14], dir, 0, 35); break;                                       /* time/div table index (0x8002BBE8, 36 entries) */
    case CTL_CHMODE: s[2] = s[2] ? 0 : 1; break;                                                    /* 0: CH-A only, 1: A+B (R9/R12 usage); other stock values unresolved */
    case CTL_A_RANGE: r = bump(&s[0x4A], dir, 0, 13); break;                                        /* volts/div index (table 0x8002BD08, 14 entries) */
    case CTL_B_RANGE: r = bump(&s[0x8C], dir, 0, 13); break;
    case CTL_A_POS: case CTL_B_POS: { uint8_t *q = s + (item == CTL_A_POS ? 0x88 : 0xC8); int32_t v = (int32_t)((uint32_t)q[0] | (uint32_t)q[1] << 8 | (uint32_t)q[2] << 16 | (uint32_t)q[3] << 24) + dir;
        if (v < -100 || v > 100) { r = APP_ERR_CTL_LIMIT; break; }                                  /* native bound (stock bound not recovered) */
        q[0] = (uint8_t)v; q[1] = (uint8_t)(v >> 8); q[2] = (uint8_t)(v >> 16); q[3] = (uint8_t)(v >> 24); break; }
    case CTL_A_COUPLING: s[0x74] = s[0x74] == 1 ? 0 : 1; break;                                     /* coupling bit = (s[0x74]==1), 0x800125D0 argument */
    case CTL_B_COUPLING: s[0xB4] = s[0xB4] == 1 ? 0 : 1; break;
    default: return APP_ERR_CTL_LIMIT;
    }
    if (r) { a->ctl_err = r; return r; }
    return ctl_commit(a, epoch, old);   /* on failure the image is restored from `old`: no partially applied setting */
}
void app_key_event(struct app *a, uint32_t ev)
{
    if (ev & (KP_EV_LONG | KP_EV_PE)) return;                                                       /* long press and PE11-modified keys: stock meaning unresolved */
    switch (ev) {
    case 2: a->img[0x131] = (a->img[0x131] & 1) ? 0 : 1; break;                                      /* stock 0x80005588: menu toggle (s[0x131]) */
    case 9: a->img[0x131] = 0; break;                                                                /* stock: 9 = confirm/exit, consumed */
    case 0x10: if (a->img[0x131] & 1) a->menu_item = (uint8_t)((a->menu_item + 1) % CTL_COUNT); break;  /* stock: next item (wraps) */
    case 0x11: if (a->img[0x131] & 1) a->menu_item = (uint8_t)((a->menu_item + CTL_COUNT - 1) % CTL_COUNT); break;
    case 6: if (a->img[0x131] & 1) (void)app_ctl_adjust(a, a->menu_item, 1); break;                 /* 6 = value up, 8 = value down (calibration-mode handler 0x8001C1A0 evidence) */
    case 8: if (a->img[0x131] & 1) (void)app_ctl_adjust(a, a->menu_item, -1); break;
    default: break;                                                                                  /* all other codes: UNIDENTIFIED */
    }
}
int app_step(struct app *a)
{
    kp_service(a);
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
