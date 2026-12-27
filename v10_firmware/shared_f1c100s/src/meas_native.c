#include "meas_if.h"
#include "meas_time.h"
int meas_native_compute(const struct meas_src *s, struct meas_res *r)
{
    int32_t vmin = 127, vmax = -128, sum = 0; uint64_t sumsq = 0; struct meas_nom nom; uint32_t lo = 0, hi = 0;
    if (!r) return MIF_ERR_ARG;
    r->valid = 0; r->n = r->n_clip_lo = r->n_clip_hi = 0; r->clipped = 0;
    if (!s || !s->d || s->repr != MS_U8_OFF128) return MIF_ERR_ARG;
    r->capture_id = s->capture_id; r->epoch = s->epoch; r->channel = s->channel; r->basis = s->basis; r->cal = s->cal;
    if (s->basis != MB_RAW) return MIF_ERR_BASIS;
    if (s->partial) return MIF_ERR_PARTIAL;
    if (s->n == 0 || s->n > 65535u) return MIF_ERR_EMPTY;
    if (s->vdiv_uv <= 0) return MIF_ERR_VDIV;
    for (uint32_t i = 0; i < s->n; i++) {
        int32_t v = (int32_t)s->d[i] - 128;
        if (v < vmin) vmin = v;
        if (v > vmax) vmax = v;
        sum += v; sumsq += (uint64_t)(v * v);
        if (s->d[i] == 0) lo++; else if (s->d[i] == 255) hi++;
    }
    if (meas_nominal_pos(vmin, vmax, sum, sumsq, s->n, s->vdiv_uv, s->pos_uv, &nom)) return MIF_ERR_POS;   /* single arithmetic definition shared with the fallback readout */
    r->n = s->n; r->n_clip_lo = lo; r->n_clip_hi = hi; r->clipped = (uint8_t)(lo || hi);
    r->min_uv = nom.vmin_uv; r->max_uv = nom.vmax_uv; r->pp_uv = nom.pp_uv; r->mean_uv = nom.avg_uv; r->dc_uv = nom.avg_uv; r->rms_uv = nom.rms_uv;
    r->valid = (uint16_t)(MV_MIN | MV_MAX | MV_PP | MV_MEAN | MV_DC | MV_RMS);
    if (s->n >= 2) { r->acrms_uv = nom.acrms_uv; r->valid |= MV_ACRMS; } else r->acrms_uv = 0;
    return MIF_OK;
}
