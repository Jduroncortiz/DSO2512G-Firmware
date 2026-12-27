#include "meas_time.h"
uint32_t meas_isqrt64(uint64_t v) { uint64_t r = 0, bit = 1ull << 62; while (bit > v) bit >>= 2; while (bit) { if (v >= r + bit) { v -= r + bit; r = (r >> 1) + bit; } else r >>= 1; bit >>= 2; } return (uint32_t)r; }
int meas_nominal(int32_t vmin, int32_t vmax, int32_t sum, uint64_t sumsq, uint32_t n, int32_t vdiv_uv, struct meas_nom *o) { return meas_nominal_pos(vmin, vmax, sum, sumsq, n, vdiv_uv, 0, o); }
int meas_nominal_pos(int32_t vmin, int32_t vmax, int32_t sum, uint64_t sumsq, uint32_t n, int32_t vdiv_uv, int64_t pos_uv, struct meas_nom *o)
{
    if (!o || !n || vdiv_uv <= 0 || vmax < vmin) return -1;
    int64_t st = vdiv_uv / 25;                                            /* stock s[0x90]/25 (signed truncation) */
    if (pos_uv > 100000000LL || pos_uv < -100000000LL) return -1;           /* stock position limit is 8 V * 1e6 (0x80010534); anything larger is not a position */
    o->vmin_uv = (int64_t)vmin * st - pos_uv; o->vmax_uv = (int64_t)vmax * st - pos_uv; o->pp_uv = (int64_t)(vmax - vmin) * st;
    int64_t mean_x = ((int64_t)sum * 1024) / (int64_t)n;                  /* code mean in 1/1024 code */
    o->avg_uv = (mean_x * st) / 1024 - pos_uv;
    uint64_t ms = (sumsq * 1024ull) / n;                                  /* mean of squares in 1/1024 code^2 */
    if (pos_uv == 0) o->rms_uv = (int64_t)((uint64_t)meas_isqrt64(ms) * (uint64_t)st / 32u);   /* sqrt(ms/1024)=sqrt(ms)/32 */
    else {                                                                 /* rms of (step*v - pos): st^2*E[v^2] - 2*pos*st*E[v] + pos^2, all exact in 64 bit (<= 2.7e18 + 1.6e15 + 1e16) */
        int64_t e2 = (int64_t)((uint64_t)st * (uint64_t)st * ms / 1024u), m1 = (mean_x * st) / 1024, r2 = e2 - 2 * pos_uv * m1 + pos_uv * pos_uv;
        o->rms_uv = r2 > 0 ? (int64_t)meas_isqrt64((uint64_t)r2) : 0;
    }
    uint64_t m2 = (uint64_t)((mean_x * mean_x) / 1024);                   /* mean^2 in 1/1024 code^2 */
    o->acrms_uv = (int64_t)((uint64_t)meas_isqrt64(ms > m2 ? ms - m2 : 0) * (uint64_t)st / 32u);
    o->valid = 1; return 0;
}
int meas_period_duty(const uint8_t *d, uint32_t n, struct meas_td *o)
{
    if (!d || !o || n < 4) return MEAS_TD_NOSIG;
    unsigned mn = 255, mx = 0; for (uint32_t i = 0; i < n; i++) { if (d[i] < mn) mn = d[i]; if (d[i] > mx) mx = d[i]; }
    unsigned pp = mx - mn; if (pp < 8) return MEAS_TD_NOSIG;
    uint32_t mid2 = mn + mx, lo2 = 2 * mn + pp / 2, hi2 = 2 * mx - pp / 2;   /* x2 scale: mid, 25 % and 75 % levels */
    int state = d[0] * 2 >= mid2 ? 1 : 0, armed = state ? (d[0] * 2 >= hi2) : (d[0] * 2 <= lo2);
    uint64_t first_r = 0, last_r = 0, hi_sum = 0; uint32_t nr = 0, nh = 0; int have_r = 0; uint64_t cur_r = 0;
    for (uint32_t i = 1; i < n; i++) {
        uint32_t a = d[i - 1] * 2u, b = d[i] * 2u;
        if (b >= hi2 || b <= lo2) armed = 1;
        if (!state && armed && a < mid2 && b >= mid2) {                        /* rising mid crossing */
            uint64_t pos = ((uint64_t)(i - 1) << 8) + ((uint64_t)(mid2 - a) << 8) / (b - a);
            if (!nr) { first_r = pos; }
            last_r = pos; nr++; cur_r = pos; have_r = 1; state = 1; armed = 0;
        } else if (state && armed && a >= mid2 && b < mid2) {                  /* falling mid crossing */
            uint64_t pos = ((uint64_t)(i - 1) << 8) + ((uint64_t)(a - mid2) << 8) / (a - b);
            if (have_r) { hi_sum += pos - cur_r; nh++; have_r = 0; }
            state = 0; armed = 0;
        }
    }
    if (nr < 2 || !nh) return MEAS_TD_NOCYCLE;
    uint64_t per = (last_r - first_r) / (nr - 1); if (!per) return MEAS_TD_NOCYCLE;
    o->period_q8 = (uint32_t)per; o->duty_x10 = (uint32_t)((hi_sum / nh) * 1000u / per); o->cycles = nr - 1;
    return 0;
}
