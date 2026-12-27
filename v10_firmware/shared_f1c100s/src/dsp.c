#include "dsp.h"
#include "meas_time.h"
#include <stddef.h>
#include "dsp_tab.inc"
void dsp_timing_make(struct dsp_timing *t, uint8_t basis, uint8_t partial, uint8_t roll, uint32_t id, uint32_t n, uint64_t rate_hz, uint32_t param)
{
    t->calibrated = 0; t->capture_id = id; t->n = n; t->period_ps = 0; t->param = param;
    if (!n) { t->status = DT_ERR_NODATA; return; }
    if (basis != DB_RAW) { t->status = DT_ERR_BASIS; return; }
    if (roll) { t->status = DT_ERR_ROLL; return; }
    if (partial) { t->status = DT_ERR_PARTIAL; return; }
    if (rate_hz == 0 || rate_hz > 1000000000000ull) { t->status = DT_ERR_RATE; return; }
    if (param == 0u) { t->status = DT_ERR_RATE; return; }
    if (param != 1u) { t->status = DT_OK_UNSCALED; return; }
    t->period_ps = 1000000000000ull / rate_hz; t->status = DT_OK_NOMINAL;
}
static int64_t volt_uv(const struct dsp_chan *c, uint32_t i, unsigned *fl)
{
    unsigned v = c->d[i]; if (v == 0 || v == 255) *fl |= DMF_CLIP;
    return ((int64_t)v - 128) * (int64_t)(c->vdiv_uv / 25) - c->pos_uv;
}
int dsp_math_check(const struct dsp_chan *a, const struct dsp_chan *b)
{
    if (!a || !b || !a->present || !b->present || !a->d || !b->d) return DM_ERR_ABSENT;
    if (a->capture_id != b->capture_id || a->tim.capture_id != b->tim.capture_id || a->tim.capture_id != a->capture_id) return DM_ERR_ID;
    if (a->n != b->n || !a->n) return DM_ERR_LEN;
    if (a->tim.status < 0 || b->tim.status != a->tim.status || a->tim.period_ps != b->tim.period_ps || a->tim.param != b->tim.param) return DM_ERR_TIMING;   /* same raw, contiguous, complete geometry and the same sampling/decimation (absolute time not required for pointwise math) */
    if (a->vdiv_uv <= 0 || b->vdiv_uv <= 0) return DM_ERR_VDIV;
    return DM_OK;
}
int dsp_math_value(enum dsp_op op, const struct dsp_chan *a, const struct dsp_chan *b, uint32_t i, int64_t *out, unsigned *flags)
{
    int r; int64_t va, vb; unsigned fl = 0;
    if ((r = dsp_math_check(a, b))) return r;
    if (op >= DOP_COUNT || i >= a->n || !out) return DM_ERR_OP;
    va = volt_uv(a, i, &fl); vb = volt_uv(b, i, &fl);
    if (va > 3000000000LL) { va = 3000000000LL; fl |= DMF_RANGE; } else if (va < -3000000000LL) { va = -3000000000LL; fl |= DMF_RANGE; }       /* physical values are < 1.5e9 uV; clamp keeps va*vb < 9e18 */
    if (vb > 3000000000LL) { vb = 3000000000LL; fl |= DMF_RANGE; } else if (vb < -3000000000LL) { vb = -3000000000LL; fl |= DMF_RANGE; }
    switch (op) {
    case DOP_ADD: *out = va + vb; break;
    case DOP_SUB12: *out = va - vb; break;
    case DOP_SUB21: *out = vb - va; break;
    case DOP_MUL: *out = (va * vb) / 1000000; break;                                   /* |va|,|vb| <= ~1.3e8 + 1e8 : product < 6e16, exact */
    default: {
        int64_t st = b->vdiv_uv / 25, q;
        if (vb == 0) { fl |= DMF_DIV0; *out = 0; break; }
        if ((vb < 0 ? -vb : vb) < st) fl |= DMF_DIVNEAR;                               /* denominator below one code step: result dominated by quantisation */
        q = (va * 1000) / vb; if (q > 1000000000LL) { q = 1000000000LL; fl |= DMF_RANGE; } else if (q < -1000000000LL) { q = -1000000000LL; fl |= DMF_RANGE; }
        *out = q; break; }
    }
    if (flags) *flags |= fl;
    return DM_OK;
}
const char *dsp_op_name(enum dsp_op op) { static const char *n[DOP_COUNT] = { "A+B", "A-B", "B-A", "AxB", "A/B" }; return op < DOP_COUNT ? n[op] : "?"; }
const char *dsp_op_unit(enum dsp_op op) { static const char *u[DOP_COUNT] = { "UV", "UV", "UV", "MV2", "MILLIRATIO" }; return op < DOP_COUNT ? u[op] : "?"; }
/* ---- FFT ---- */
static int16_t fre[DSP_FFT_MAX], fim[DSP_FFT_MAX];
static int32_t sin1024(unsigned i) { i &= 1023u; if (i <= 256u) return dsp_sin_q[i]; if (i <= 512u) return dsp_sin_q[512u - i]; if (i <= 768u) return -dsp_sin_q[i - 512u]; return -dsp_sin_q[1024u - i]; }
unsigned dsp_fft_fit(uint32_t n, unsigned req)
{
    unsigned s = req >= 1024u ? 1024u : req >= 512u ? 512u : 256u;
    while (s > 256u && n < s) s >>= 1;
    return n >= s ? s : 0;
}
int dsp_fft_run(struct dsp_fft_res *r, const uint8_t *d, uint32_t n_avail, unsigned N, unsigned win, unsigned dc, const struct dsp_timing *tim)
{
    unsigned i, j, m, k, stride, lg = 0; int32_t mean = 0;
    if (!r || !d || win > DW_HANN || dc > DDC_REMOVE) return DF_ERR_ARG;
    if (N != 256u && N != 512u && N != 1024u) return DF_ERR_SIZE;
    if (n_avail < N) return DF_ERR_NODATA;
    r->status = DF_OK; r->win = (uint8_t)win; r->dc = (uint8_t)dc; r->n = (uint16_t)N; r->clip_lo = r->clip_hi = 0;
    for (i = 0; i < N; i++) { if (d[i] == 0) r->clip_lo++; else if (d[i] == 255) r->clip_hi++; mean += (int32_t)d[i] - 128; }
    if (dc == DDC_REMOVE) mean = (mean * 256 + (int32_t)(N / 2) * (mean >= 0 ? 1 : -1)) / (int32_t)N; else mean = 0;      /* mean in 1/256 code */
    stride = 1024u / N; while ((1u << lg) < N) lg++;
    for (i = 0; i < N; i++) {
        int32_t x = ((int32_t)d[i] - 128) * 256 - mean;                                 /* Q8 code, |x| <= 32768 */
        if (win == DW_HANN) { int32_t c = sin1024(256u + i * stride), w = (32768 - c) / 2; if (w > 32767) w = 32767; x = (x * w + 16384) >> 15; }
        if (x > 32767) x = 32767; else if (x < -32768) x = -32768;
        for (j = 0, m = i, k = 0; k < lg; k++) { j = (j << 1) | (m & 1u); m >>= 1; }
        fre[j] = (int16_t)x; fim[j] = 0;
    }
    for (m = 2; m <= N; m <<= 1) {                                                      /* decimation in time, 1/2 per stage: output = DFT / N */
        unsigned h = m >> 1, tw = 1024u / m;
        for (k = 0; k < N; k += m) for (j = 0; j < h; j++) {
            int32_t wr = sin1024(256u + j * tw), wi = -sin1024(j * tw);                  /* exp(-j 2 pi j/m) */
            int32_t br = fre[k + j + h], bi = fim[k + j + h];
            int32_t tr = (wr * br - wi * bi + 16384) >> 15, ti = (wr * bi + wi * br + 16384) >> 15;
            int32_t ar = fre[k + j], ai = fim[k + j];
            fre[k + j] = (int16_t)((ar + tr + 1) >> 1); fim[k + j] = (int16_t)((ai + ti + 1) >> 1);
            fre[k + j + h] = (int16_t)((ar - tr + 1) >> 1); fim[k + j + h] = (int16_t)((ai - ti + 1) >> 1);
        }
    }
    for (k = 0; k <= N / 2; k++) { uint64_t p = (uint64_t)((int64_t)fre[k] * fre[k] + (int64_t)fim[k] * fim[k]); uint32_t v = meas_isqrt64(p); r->mag[k] = (uint16_t)(v > 65535u ? 65535u : v); }
    { unsigned pk = 1; uint32_t best = 0;                                              /* dominant component: largest non-DC bin */
      for (k = 1; k < N / 2; k++) if (r->mag[k] > best) { best = r->mag[k]; pk = k; }
      r->peak_bin = (uint16_t)pk; r->peak_frac16 = 0;
      if (best && pk >= 2 && pk + 1 < N / 2) {
          int32_t l = r->mag[pk - 1], c = r->mag[pk], u = r->mag[pk + 1], den = 2 * c - l - u;
          if (den > 0 && c >= l && c >= u) { int32_t f = ((u - l) * 16) / (2 * den); if (f > 8) f = 8; if (f < -8) f = -8; r->peak_frac16 = (int16_t)f; }
      }
      r->peak_amp_q8 = win == DW_HANN ? 4u * best : 2u * best; }                       /* one-sided amplitude: 2|X|/CG, CG = 1 (rect) or 1/2 (Hann); bin-centred peaks only, scalloping loss not corrected */
    r->tim_status = tim ? tim->status : (int8_t)DT_ERR_NODATA; r->calibrated = tim ? tim->calibrated : 0; r->capture_id = tim ? tim->capture_id : 0;
    r->freq_valid = tim && tim->status == DT_OK_NOMINAL && tim->period_ps && tim->n >= N;
    r->period_ps = tim ? tim->period_ps : 0; r->peak_f_mhz = 0; r->bin_hz_x1000 = 0;
    if (r->freq_valid) {
        uint64_t den = tim->period_ps * (uint64_t)N;                                    /* fs/N = 1e12/(period_ps*N) Hz; milli-Hz: 1e15/den */
        r->bin_hz_x1000 = (uint64_t)(1000000000000000ull / den);
        r->peak_f_mhz = (uint64_t)(((uint64_t)r->peak_bin * 16u + (uint64_t)(int64_t)(r->peak_frac16)) * 1000000000000000ull / 16u / den);
    }
    return DF_OK;
}
int64_t dsp_q8_to_uv(uint32_t q8, int32_t vdiv_uv) { return vdiv_uv > 0 ? (int64_t)q8 * (vdiv_uv / 25) / 256 : 0; }
int32_t dsp_db_q4(uint32_t x)
{
    unsigned e = 0; uint32_t m, idx, fr; uint64_t l2;
    if (!x) return -1;
    while ((x >> e) > 1u) e++;
    m = e >= 5 ? x >> (e - 5) : x << (5 - e);                                         /* 32..63 : mantissa in 1/32 steps (1+i/32) */
    idx = m - 32u; if (idx > 31u) idx = 31u;
    fr = e >= 10 ? (x >> (e - 10)) & 31u : ((x << (10 - e)) & 31u);                  /* sub-step bits for linear interpolation */
    l2 = (uint64_t)dsp_log2_q16[idx] + ((uint64_t)(dsp_log2_q16[idx + 1] - dsp_log2_q16[idx]) * fr) / 32u;
    return (int32_t)((((uint64_t)e * 65536u + l2) * 6165u) >> 22);                         /* log2 * 6.0206 dB * 16 = log2 * 96.33 = log2 * 6165/64 */
}
const char *dsp_err_name(int st)
{
    switch (st) { case 0: return "OK"; case DM_ERR_ABSENT: return "ABSENT"; case DM_ERR_ID: return "ID"; case DM_ERR_LEN: return "LEN"; case DM_ERR_TIMING: return "TIMING"; case DM_ERR_VDIV: return "VDIV";
    case DM_ERR_OP: return "OP"; case DF_ERR_ARG: return "ARG"; case DF_ERR_SIZE: return "SIZE"; case DF_ERR_NODATA: return "NODATA"; default: return "UNKNOWN"; }
}
const char *dsp_tim_name(int st)
{
    switch (st) { case DT_OK_NOMINAL: return "NOMINAL"; case DT_OK_UNSCALED: return "UNSCALED"; case DT_ERR_NODATA: return "NODATA"; case DT_ERR_BASIS: return "BASIS"; case DT_ERR_PARTIAL: return "PARTIAL"; case DT_ERR_ROLL: return "ROLL";
    case DT_ERR_RATE: return "RATE"; case DT_ERR_LEN: return "LEN"; default: return "UNKNOWN"; }
}
