/* FW-DEV-03: application glue for math channels and the FFT. Display-only controls; the acquisition configuration (a->img, a->set, the session) is never written here.
 * Data source: the RETAINED RAW capture owned by the session (rec.valid), identity rec.seq, with the timing contract of dsp.h. Display envelopes / resampled columns are never used. */
#include "app.h"
static uint32_t gw(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static int64_t g64s(const uint8_t *p) { return (int64_t)((uint64_t)gw(p) | (uint64_t)gw(p + 4) << 32); }
static const uint32_t tab125[19] = { 1, 2, 5, 10, 20, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 20000, 50000, 100000, 200000, 500000, 1000000 };
static unsigned default_scale(unsigned op) { return op == DOP_MUL ? 18u : 9u; }       /* 1 V/div, 1 V^2/div (1e6 mV^2), ratio 1/div */
int64_t app_math_per_div(const struct app *a)
{
    unsigned op = a->dsp.math_op; int64_t t = tab125[a->dsp.math_scale > 18 ? 18 : a->dsp.math_scale];
    return op == DOP_MUL || op == DOP_DIV ? t : t * 1000;                             /* V ops in uV (table in mV), V^2 in mV^2, ratio in milli-ratio */
}
int app_dsp_chan(const struct app *a, unsigned ch, struct dsp_chan *c)
{
    uint32_t n = 0; const uint8_t *d; unsigned pv; int64_t vd, mul;
    c->d = 0; c->n = 0; c->capture_id = 0; c->vdiv_uv = 0; c->pos_uv = 0; c->present = 0; c->tim.status = DT_ERR_NODATA; c->tim.calibrated = 0; c->tim.capture_id = 0; c->tim.n = 0; c->tim.period_ps = 0;
    if (ch > 1u || (ch == 1u && a->img[2] != 1)) return DM_ERR_ABSENT;
    if (!a->wf_valid || a->wf_epoch != a->set_epoch) return DM_ERR_ID;                                   /* settings changed since the capture: voltage conversion no longer applies */
    d = acq_session_samples(&a->ses, ch, &n);
    if (!d || !n) { if (a->fi_valid) { c->tim.status = DT_ERR_BASIS; return DM_ERR_TIMING; } return DM_ERR_ABSENT; }
    pv = a->img[ch ? 0xB5 : 0x75]; mul = pv == 1 ? 10 : pv == 2 ? 100 : 1;
    vd = (int64_t)gw(a->img + (ch ? 0x90 : 0x4C)) * mul; if ((int32_t)gw(a->img + (ch ? 0x90 : 0x4C)) <= 0 || vd > 2000000000LL) return DM_ERR_VDIV;
    c->d = d; c->n = n; c->capture_id = a->ses.rec.seq; c->vdiv_uv = (int32_t)vd;
    c->pos_uv = g64s(a->img + (a->img[0] ? (ch ? 0x98 : 0x58) : (ch ? 0xC0 : 0x80))) * mul;           /* tip-referred, like the stored retained capture's latched position */
    dsp_timing_make(&c->tim, a->ses.rec.interp ? DB_RESAMPLED : DB_RAW, a->ses.rec.partial, a->ses.rec.roll, a->ses.rec.seq, n, (uint64_t)g64s(a->img + 0xD0), a->ses.rec.param);
    c->present = 1; return DM_OK;
}
static int math_pair(const struct app *a, struct dsp_chan *ca, struct dsp_chan *cb)
{
    int r; if ((r = app_dsp_chan(a, 0, ca))) return r; if ((r = app_dsp_chan(a, 1, cb))) return r; return dsp_math_check(ca, cb);
}
int app_math_sample(const struct app *a, uint32_t i, int64_t *v, unsigned *fl)
{
    struct dsp_chan ca, cb; int r = math_pair(a, &ca, &cb); if (r) return r;
    return dsp_math_value((enum dsp_op)a->dsp.math_op, &ca, &cb, i, v, fl);
}
int app_math_ready(const struct app *a)
{
    return a->dsp.math_en && a->dsp.math_status == DM_OK && a->dsp.math_id == a->ses.rec.seq && a->ses.rec.valid && a->wf_valid && a->wf_epoch == a->set_epoch;
}
const char *app_dsp_status_txt(int st)
{
    switch (st) {
    case 0: return "OK";
    case DM_ERR_ABSENT: return "NO CHANNEL/DATA"; case DM_ERR_ID: return "STALE/ID MISMATCH"; case DM_ERR_LEN: return "LENGTH MISMATCH"; case DM_ERR_TIMING: return "TIMING INVALID";
    case DM_ERR_VDIV: return "SCALE INVALID"; case DM_ERR_OP: return "BAD OP"; case DF_ERR_NODATA: return "RECORD TOO SHORT"; case DF_ERR_SIZE: return "BAD SIZE"; default: return "ERROR";
    }
}
static void dsp_run_math(struct app *a)
{
    struct dsp_chan ca, cb; struct app_dsp *d = &a->dsp; int r = math_pair(a, &ca, &cb); uint32_t i;
    d->math_status = (int8_t)r; d->math_tim = (int8_t)DT_ERR_NODATA; d->math_id = 0; d->math_n = 0; d->math_clip = d->math_div0 = d->math_near = d->math_range = 0; d->math_min = d->math_max = 0;
    if (r) return;
    d->math_tim = (int8_t)(ca.tim.status < 0 ? ca.tim.status : cb.tim.status < 0 ? cb.tim.status : (ca.tim.status == DT_OK_NOMINAL && cb.tim.status == DT_OK_NOMINAL) ? DT_OK_NOMINAL : DT_OK_UNSCALED);
    for (i = 0; i < ca.n; i++) {
        int64_t v; unsigned fl = 0; if (dsp_math_value((enum dsp_op)d->math_op, &ca, &cb, i, &v, &fl)) { d->math_status = DM_ERR_OP; return; }
        if (fl & DMF_CLIP) d->math_clip++;
        if (fl & DMF_DIVNEAR) d->math_near++;
        if (fl & DMF_RANGE) d->math_range++;
        if (fl & DMF_DIV0) { d->math_div0++; continue; }
        if (!d->math_n || v < d->math_min) d->math_min = v;
        if (!d->math_n || v > d->math_max) d->math_max = v;
        d->math_n++;
    }
    d->math_id = ca.capture_id; d->math_runs++;
}
static void dsp_run_fft(struct app *a)
{
    struct dsp_chan c; struct app_dsp *d = &a->dsp; int r = app_dsp_chan(a, d->fft_ch, &c); unsigned N;
    d->fft.status = (int8_t)(d->fft_status = (int8_t)r); d->fft.n = 0; d->fft.capture_id = 0; d->fft.freq_valid = 0;
    if (!r && c.tim.status < 0) r = DM_ERR_TIMING;                                                        /* resampled / partial / roll / no-rate records are never transformed */
    if (r) { d->fft_status = (int8_t)r; d->fft.status = (int8_t)r; d->fft.tim_status = c.tim.status; return; }
    N = dsp_fft_fit(c.n, 256u << d->fft_size); if (!N) { d->fft_status = DF_ERR_NODATA; d->fft.status = DF_ERR_NODATA; return; }
    r = dsp_fft_run(&d->fft, c.d, c.n, N, d->fft_win, d->fft_dc, &c.tim);
    d->fft_status = (int8_t)r; d->fft_vdiv_uv = c.vdiv_uv; if (!r) d->fft_runs++;
}
void app_dsp_update(struct app *a)
{
    struct app_dsp *d = &a->dsp; uint32_t par, valid = a->ses.rec.valid ? 1u : 0u;
    if (!d->math_en && !d->fft_en) return;
    par = (uint32_t)d->math_en | (uint32_t)d->math_op << 1 | (uint32_t)d->fft_en << 4 | (uint32_t)d->fft_ch << 5 | (uint32_t)d->fft_size << 6 | (uint32_t)d->fft_win << 8 | (uint32_t)d->fft_dc << 9 | (uint32_t)a->img[2] << 10 | valid << 31;
    if (!d->dirty && a->ses.rec.seq == d->stamp_id && a->set_epoch == d->stamp_epoch && par == d->stamp_par) return;                    /* same capture, same parameters: nothing to do (STOP keeps the result) */
    if (!d->dirty && par == d->stamp_par && d->last_frame && a->frames - d->last_frame < DSP_MIN_FRAMES) return;                         /* streaming captures: bounded update rate */
    if (d->math_en) dsp_run_math(a);
    if (d->fft_en) dsp_run_fft(a);
    d->stamp_id = a->ses.rec.seq; d->stamp_epoch = a->set_epoch; d->stamp_par = par; d->last_frame = a->frames ? a->frames : 1u; d->dirty = 0;
}
int app_dsp_ctl(struct app *a, unsigned item, int dir)
{
    struct app_dsp *d = &a->dsp; int v;
    if (a->rv_valid) return APP_ERR_GATED;                                                               /* saved-record viewer owns the screen */
    switch (item) {
    case CTL_MATH_EN: if (!d->math_en && a->img[2] != 1) return APP_ERR_GATED; d->math_en = (uint8_t)!d->math_en; break;     /* needs both channels */
    case CTL_MATH_OP: v = ((int)d->math_op + dir + DOP_COUNT) % DOP_COUNT; d->math_op = (uint8_t)v; d->math_scale = (uint8_t)default_scale((unsigned)v); break;
    case CTL_MATH_SCALE: v = (int)d->math_scale + dir; if (v < 0 || v > 18) return APP_ERR_CTL_LIMIT; d->math_scale = (uint8_t)v; return 0;     /* display only: no recompute */
    case CTL_MATH_POS: v = (int)d->math_pos + dir; if (v < -10 || v > 10) return APP_ERR_CTL_LIMIT; d->math_pos = (int8_t)v; return 0;
    case CTL_FFT_EN: d->fft_en = (uint8_t)!d->fft_en; break;
    case CTL_FFT_CH: if (a->img[2] != 1 && !d->fft_ch) return APP_ERR_GATED; d->fft_ch = (uint8_t)!d->fft_ch; break;
    case CTL_FFT_SIZE: v = (int)d->fft_size + dir; if (v < 0 || v > 2) return APP_ERR_CTL_LIMIT; d->fft_size = (uint8_t)v; break;
    case CTL_FFT_WIN: d->fft_win = (uint8_t)!d->fft_win; break;
    default: d->fft_dc = (uint8_t)!d->fft_dc; break;
    }
    d->dirty = 1; return 0;
}
