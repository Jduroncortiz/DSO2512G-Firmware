#include "meas_stock.h"
static int64_t sdiv(int64_t a, int64_t b) { return b == 0 ? 0 : a / b; }               /* stock 0x800005D0: signed 64-bit divide, 0 for a zero divisor */
static int32_t d25(int32_t x) { int32_t h = (int32_t)(((int64_t)0x51EB851F * x) >> 32); return (h >> 3) - (h >> 31); }
/* 128-bit radicand as hi:lo; digit-by-digit square root */
static uint64_t isqrt128(uint64_t nh, uint64_t nl, int *rem_nz)
{
    uint64_t res = 0, rh = 0, rl = 0;                                                    /* remainder rh:rl (up to 66 bits) */
    for (int i = 63; i >= 0; i--) {
        uint64_t two = i >= 32 ? (nh >> (2 * (i - 32))) & 3u : (nl >> (2 * i)) & 3u;
        rh = (rh << 2) | (rl >> 62); rl = (rl << 2) | two;
        uint64_t th = res >> 62, tl = (res << 2) | 1u;                                   /* trial = (res << 2) | 1 */
        if (rh > th || (rh == th && rl >= tl)) { uint64_t nl2 = rl - tl; rh = rh - th - (rl < tl); rl = nl2; res = (res << 1) | 1u; } else res <<= 1;
    }
    *rem_nz = (rh | rl) != 0; return res;
}
uint64_t meas_sqrt_bits(uint32_t y)
{
    int L = 0, k, nz; uint64_t q, mant, nh, nl; unsigned sh;
    if (y == 0) return 0;
    for (uint32_t t = y; t; t >>= 1) L++;
    sh = (unsigned)((109 - L) % 2 == 0 ? 109 - L : 110 - L);                              /* radicand y << sh has 109 or 110 bits, root has 55 bits */
    if (sh >= 64) { nh = (uint64_t)y << (sh - 64); nl = 0; } else { nh = sh ? (uint64_t)y >> (64 - sh) : 0; nl = (uint64_t)y << sh; }
    q = isqrt128(nh, nl, &nz); k = (int)(sh / 2);
    mant = q >> 2; { int guard = (int)((q >> 1) & 1u), sticky = (int)(q & 1u) | nz; if (guard && (sticky || (mant & 1u))) mant++; }
    { int e = 2 - k + 52;                                                                  /* value = mant * 2^(2-k), mant in [2^52, 2^53] */
      if (mant == (1ull << 53)) { mant >>= 1; e++; }
      return ((uint64_t)(e + 1023) << 52) | (mant & ((1ull << 52) - 1u)); }
}
static int64_t isqrt_scaled(uint32_t y, unsigned mul)                                    /* (int64)(sqrt((double)y) * mul), mul in {1,100,1000,10000} (soft-float multiply is correctly rounded) */
{
    union { uint64_t u; double d; } r; r.u = meas_sqrt_bits(y);
    if (mul != 1) r.d *= (double)mul;
    return (int64_t)r.d;
}
void meas_stock_volts_n(const uint8_t *buf, uint32_t n, uint8_t smax, uint8_t smin, int32_t vdiv, int64_t pos, uint16_t gain, struct meas_stock_out *o)
{
    int32_t lr = d25(vdiv), sum = 0, mx = -128, mn = 128; uint64_t sq = 0;
    int64_t q4 = sdiv((int64_t)-vdiv - 0, 1);
    for (uint32_t i = 0; i < n; i++) {
        int32_t v = (int32_t)buf[i] - 128; int64_t d;
        sum += v; d = (int64_t)(int32_t)((uint32_t)lr * (uint32_t)v) - pos;
        sq += (uint64_t)d * (uint64_t)d;
        if (v > mx) mx = v;
        if (v < mn) mn = v;
    }
    o->raw_max = (int16_t)mx; o->raw_min = (int16_t)mn;
    { int64_t a = (int64_t)(int32_t)((uint32_t)lr * (uint32_t)((int32_t)smax - 128)) - pos, b = (int64_t)(int32_t)((uint32_t)lr * (uint32_t)((int32_t)smin - 128)) - pos;
      o->max = sdiv((int64_t)((uint64_t)a * gain), 1010); o->min = sdiv((int64_t)((uint64_t)b * gain), 1010); o->pp = o->max - o->min; }
    { int64_t t = sdiv((int64_t)lr * (int64_t)sum, n) - pos; o->avg = sdiv((int64_t)((uint64_t)t * gain), 970); }
    { int64_t x = sdiv((int64_t)sq, n);
      if (x <= 2000000000LL) o->rms = isqrt_scaled((uint32_t)x, 1);
      else { int64_t x2 = sdiv(x, 10000); if (x2 <= 2000000000LL) o->rms = isqrt_scaled((uint32_t)x2, 100);
             else { int64_t x3 = sdiv(x, 1000000); if (x3 <= 2000000000LL) o->rms = isqrt_scaled((uint32_t)x3, 1000); else o->rms = isqrt_scaled((uint32_t)sdiv(x, 100000000), 10000); } } }
    (void)q4;
    /* post-processing 0x80006E00..0x800070C4 */
    { int clip_lo = smin < 6, clip_hi = smax > 0xFA; int64_t quarter = (int64_t)(-vdiv) / 4, nq = quarter, pq = (int64_t)vdiv / 4;   /* nq = -vdiv/4 (trunc), pq = vdiv/4 */
      int64_t f50p = (int64_t)(((int32_t)(((int64_t)0x51EB851F * vdiv) >> 32) >> 4) - ((int32_t)(((int64_t)0x51EB851F * vdiv) >> 32) >> 31));       /* vdiv/50 */
      int64_t f50n = (int64_t)(((int32_t)(((int64_t)0x51EB851F * (-vdiv)) >> 32) >> 4) - ((int32_t)(((int64_t)0x51EB851F * (-vdiv)) >> 32) >> 31));  /* -vdiv/50 */
      if (clip_lo || clip_hi) o->pp = 1; else if ((int32_t)smax - (int32_t)smin < 10) o->pp = 0;
      if (nq < o->min && o->min < pq && nq < o->max && o->max < pq) { o->min = 0; o->max = 0; o->pp = 0; }
      if ((uint32_t)((int32_t)smax - 6) >= 0xF5u) o->max = 1; else if (o->max < o->avg) o->max = o->avg;
      if ((uint32_t)((int32_t)smin - 6) >= 0xF5u) o->min = 1; else if (o->avg < o->min) o->min = o->avg;
      if (clip_lo || clip_hi) { o->avg = 1; o->rms = 1; }
      else {
          if (o->pp <= 1) { if (nq < o->avg && o->avg < pq) o->avg = 0; else if (f50n < o->avg && o->avg < f50p) o->avg = 0; }
          else if (f50n < o->avg && o->avg < f50p) o->avg = 0;
          if (o->pp <= 1) { if (nq < o->rms && o->rms < pq) o->rms = 0; else if (f50n < o->rms && o->rms < f50p) o->rms = 0; }
          else if (f50n < o->rms && o->rms < f50p) o->rms = 0;
      }
      if (smin > smax) { o->pp = 1; o->avg = 1; o->rms = 1; o->max = 1; o->min = 1; } }
}

static int cnt2(const uint8_t *buf, uint32_t n, uint32_t lvl)
{ uint32_t c = 0, i = 0; if (!n) return 0; do { uint32_t b = buf[i]; i = (i + 1) & 0xFFFF; if (b == lvl || b == lvl + 1) c = (c + 1) & 0xFFFF; } while (i < n); return (int)c; }
void meas_stock_topbase(const uint8_t *buf, uint32_t n, int16_t raw_max, int16_t raw_min, uint8_t smax, uint8_t smin,
                        int32_t vdiv, int64_t pos, uint16_t gain, struct meas_stock_tb *o)
{
    uint32_t top = (uint8_t)((uint8_t)raw_max + 0x80), base = (uint8_t)((uint8_t)raw_min + 0x80), mid = (top + base) >> 1, limit = top, fp = (n * 0xCCCDu) >> 20;
    int32_t t = (int32_t)top - (int32_t)mid; uint32_t lvl = (uint32_t)((int32_t)mid + ((t + (int32_t)((uint32_t)(t >> 31) >> 30)) >> 2)) & 0xFF, best = 0;
    while (lvl < limit) { uint32_t c = (uint32_t)cnt2(buf, n, lvl); if (c > best && c >= fp) { best = c & 0xFF; top = lvl & 0xFF; } lvl = (lvl + 2) & 0xFFFF; }
    int32_t t2 = (int32_t)mid - (int32_t)base; uint32_t lim2 = (uint32_t)((int32_t)mid - ((t2 + (int32_t)((uint32_t)(t2 >> 31) >> 30)) >> 2)) & 0xFF; best = 0; lvl = base;
    while (lvl < lim2) { uint32_t c = (uint32_t)cnt2(buf, n, lvl); if (c > best && c >= fp) { best = c & 0xFF; base = lvl & 0xFF; } lvl = (lvl + 2) & 0xFFFF; }
    { int32_t x = (int32_t)((uint32_t)((int32_t)top - 128) * (uint32_t)vdiv); int64_t a = (int64_t)d25(x) - pos; o->top = sdiv((int64_t)((uint64_t)a * gain), 1000); }
    { int32_t x = (int32_t)((uint32_t)((int32_t)base - 128) * (uint32_t)vdiv); int64_t a = (int64_t)d25(x) - pos; o->base = sdiv((int64_t)((uint64_t)a * gain), 1000); }
    o->span = o->top - o->base;
    if (smin < 6 || smax > 0xFA) o->span = 1; else if ((int32_t)(top - base) < 10) o->span = 0;
    if (top - 6 >= 0xF5u) o->top = 1;
    if (base - 6 >= 0xF5u) o->base = 1;
    if (smin > smax) o->span = o->top = o->base = 1;
}
void meas_stock_freq(const uint8_t *buf, uint32_t n, int16_t rmax, int16_t rmin, uint8_t smax, uint8_t smin,
                     uint8_t s1, uint8_t tbi, uint64_t tb, uint32_t g14, struct meas_stock_fq *o)
{
    uint16_t runs[100]; uint32_t ip = 0, cnt = 1, st = 0, lvl = 0, first = 0, i = 0;
    int32_t mx = rmax, mn = rmin, mid = mx + mn, d = mx - mn; mid = (mid + (int32_t)((uint32_t)mid >> 31)) >> 1;
    int32_t sh = (s1 == 4) ? 2 : 3, bias = (int32_t)((uint32_t)(d >> 31) >> (32 - sh)), q = (d + bias) >> sh;
    int32_t hi = (int16_t)(mid + q), lo = (int16_t)(mid - q);
    o->t_hi = o->t_lo = o->period = o->freq = 0; o->duty_hi = o->duty_lo = o->pairs = 0;
    if (n) do {
        int32_t v = (int32_t)buf[i] - 128; i = (i + 1) & 0xFFFF;
        if (st == 0) { if (v > hi) { lvl = 1; st = 1; } else if (v < lo) { lvl = 0; st = 1; } }
        else {
            uint32_t nl = v > hi ? 1u : (lo > v ? 0u : lvl);
            if (st == 1) { if (nl != lvl) { lvl = nl; if (nl == 1) first = 1; st = 2; cnt = 1; } }
            else if (nl == lvl) cnt = (cnt + 1) & 0xFFFF;
            else if (ip < 100) { runs[ip++] = (uint16_t)cnt; cnt = 1; lvl = nl; }
        }
    } while (i < n);
    uint32_t pairs = ip >> 1;
    if (!pairs || (int32_t)smax - (int32_t)smin < 0x19) return;
    uint64_t a = 0, b = 0;
    for (uint32_t k = 0; k < pairs; k++) { a += first ? runs[2 * k] : runs[2 * k + 1]; b += first ? runs[2 * k + 1] : runs[2 * k]; }
    uint64_t tot = a + b, den = (uint64_t)pairs * g14;
    o->duty_hi = (uint16_t)sdiv((int64_t)(a * 1000), (int64_t)tot);
    o->duty_lo = (uint16_t)sdiv((int64_t)(b * 1000), (int64_t)tot);
    o->t_hi = sdiv((int64_t)(a * 1000000u * tb), (int64_t)den);
    o->t_lo = sdiv((int64_t)(b * 1000000u * tb), (int64_t)den);
    if (tbi >= 0x19) o->period = (int64_t)((uint64_t)sdiv((int64_t)(tot * 1000u * tb), (int64_t)den) * 1000u);
    else o->period = sdiv((int64_t)(tot * 1000000u * tb), (int64_t)den);
    o->freq = sdiv(1000000000000000000LL, o->period);
    o->pairs = (uint16_t)pairs;
}

void meas_stock_volts(const uint8_t *buf, uint8_t smax, uint8_t smin, int32_t vdiv, int64_t pos, uint16_t gain, struct meas_stock_out *o)
{ meas_stock_volts_n(buf, MEAS_STOCK_N, smax, smin, vdiv, pos, gain, o); }
