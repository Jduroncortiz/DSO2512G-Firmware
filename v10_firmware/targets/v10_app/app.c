#include "app.h"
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
    a->phase = r ? APP_NO_CONFIG : APP_RUN; a->cfg_applied = 1;   /* R9 path: caller owns hardware configuration, no apply_config here */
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
    a->clk_w = clk_w; a->cfg_applied = 0; a->phase = APP_NO_CONFIG; a->ses.state = ACQ_NO_CONFIG;
    if ((r = acq_settings_refresh(a->img, &a->ram, &a->notes))) { a->cfg_reason = r; return r; }
    acq_settings_view(a->img, &a->set); a->set.cfg.trig_wrap = a->ram.w8; a->set.rate_from_image = 0;
    if ((r = acq_timebase_word(clk_w, a->set.rate_d, a->set.cfg.chb_enable, &(uint32_t){0}))) { a->cfg_reason = r; return r; }
    if ((r = acq_session_set_cfg(&a->ses, &a->set.cfg, a->set.scale_d0))) { a->cfg_reason = r; return r; }
    a->cfg_reason = 0; a->phase = APP_RUN;
    return FPGA_OK;
}
static void stats(struct app *a)
{
    uint32_t n; const uint8_t *d = acq_session_samples(&a->ses, 0, &n);
    a->st.valid = 0;
    if (!d || !n) return;
    int32_t mn = 128, mx = -128, sum = 0;
    for (uint32_t i = 0; i < n; i++) { int32_t v = (int32_t)d[i] - 128; sum += v; if (v > mx) mx = v; if (v < mn) mn = v; }   /* same accumulators as meas_accumulate (S loop) */
    a->st.vmin = mn; a->st.vmax = mx; a->st.sum = sum; a->st.n = n; a->st.valid = 1;
}
int app_step(struct app *a)
{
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
