#include "acq_derive.h"
#include "acq_settings.h"
#ifdef ACQ_DERIVE_TRACE
#include <stdio.h>
#define TR(...) printf(__VA_ARGS__)
#else
#define TR(...) ((void)0)
#endif
/* helpers declared in aeabi_div.c */
void f1c_sdivmod64(int64_t n, int64_t d, int64_t *q, int64_t *r);
static const uint32_t K_TB_M[3] = { 1u, 2u, 5u };
static uint64_t tb_entry(unsigned i) { uint64_t p = 1; for (unsigned k = 0; k < i / 3u; k++) p *= 10u; return p * K_TB_M[i % 3u]; }   /* == 8-byte table at 0x8002BBE8, entries 0..35 */
static const int32_t VT[14] = { 500, 1000, 2000, 5000, 10000, 20000, 50000, 100000, 200000, 500000, 1000000, 2000000, 5000000, 10000000 };   /* table 0x8002BD08 entries 0..13 (read from the stock image) */
static int32_t vt_entry(unsigned i) { return VT[i]; }
static uint32_t g32(const uint8_t *s, unsigned o) { return s[o] | (uint32_t)s[o + 1] << 8 | (uint32_t)s[o + 2] << 16 | (uint32_t)s[o + 3] << 24; }
static uint64_t g64(const uint8_t *s, unsigned o) { return g32(s, o) | (uint64_t)g32(s, o + 4) << 32; }
static void p32(uint8_t *s, unsigned o, uint32_t v) { s[o] = (uint8_t)v; s[o + 1] = (uint8_t)(v >> 8); s[o + 2] = (uint8_t)(v >> 16); s[o + 3] = (uint8_t)(v >> 24); }
static void p64(uint8_t *s, unsigned o, uint64_t v) { p32(s, o, (uint32_t)v); p32(s, o + 4, (uint32_t)(v >> 32)); }
static void p16(uint8_t *s, unsigned o, uint32_t v) { s[o] = (uint8_t)v; s[o + 1] = (uint8_t)(v >> 8); }
static int g_div0;   /* set when a zero divisor was seen (single-threaded firmware; stock helper 0x800005D0 returns 0 for a zero divisor, verified in the ARM model) */
static int64_t sdiv(int64_t a, int64_t b) { int64_t q, r; if (b == 0) { g_div0 = 1; return 0; } f1c_sdivmod64(a, b, &q, &r); return q; }
/* stock signed /25 and /1000 by multiply-high (0x51EB851F, 0x10624DD3) */
static int32_t d25(int32_t x) { int32_t h = (int32_t)(((int64_t)0x51EB851F * x) >> 32); return (h >> 3) - (h >> 31); }
static int32_t d1000(int32_t x) { int32_t h = (int32_t)(((int64_t)0x10624DD3 * x) >> 32); return (h >> 6) - (h >> 31); }
/* 0x80013100: scaled 64-bit product A*B/1e12 with overflow-avoiding pre-scaling (ladder reconstructed from the disassembly) */
static int64_t mulscaled(int64_t A, int64_t B)
{
    int sl, r8; int64_t a = A, b = B; uint64_t prod; int64_t div;
    if (A > 1000000000LL) { a = sdiv(A, 1000000); sl = 2; } else if (A > 1000000LL) { a = sdiv(A, 1000); sl = 1; } else sl = 0;
    if (B < -1000000000000000LL || B > 1000000000000000LL) { b = sdiv(B, 1000000); r8 = 2; }
    else if (B < -1000000000000LL || B > 1000000000000LL) { b = sdiv(B, 1000); r8 = 1; }
    else r8 = 0;
    prod = (uint64_t)a * (uint64_t)b;
    switch (sl * 3 + r8) {
    case 0: div = 1000000000000LL; break;
    case 1: case 3: div = 1000000000LL; break;
    case 2: case 4: case 6: div = 1000000LL; break;
    case 5: case 7: div = 1000LL; break;
    default: return (int64_t)prod;     /* sl==2 && r8==2: no division */
    }
    return sdiv((int64_t)prod, div);
}
static int vertical(uint8_t *s, unsigned io, unsigned o_sc, unsigned o_off, unsigned o_a, unsigned o_sum, unsigned o_tot, unsigned o_q, int32_t *q)
{
    /* o_sc: scale copy (0x4C/0x90), io: index byte (0x4A/0x8C), o_off: int32 (0x50/0x94), o_a: s64 (0x58/0x98), o_sum: s64 base (0x60/0xA0), o_tot: s64 (0x68/0xA8), o_q: result (0x70/0xB0) */
    unsigned vi = s[io]; int32_t r2, r0, X, Y; int64_t sum;
    if (vi > 13) return ACQ_DV_ERR_IDX;
    r2 = vt_entry(vi); p32(s, o_sc, (uint32_t)r2);
    r0 = d25((int32_t)((uint32_t)r2 * g32(s, o_off)));
    p64(s, o_a, (uint64_t)(int64_t)r0);
    sum = (int64_t)(g64(s, o_sum) + (uint64_t)(int64_t)r0);
    X = d25((int32_t)(((uint32_t)r2 << 7) - (uint32_t)r2)); Y = d25((int32_t)((uint32_t)r2 - ((uint32_t)r2 << 7)));
    if ((int64_t)X < sum) sum = X; else if (sum < (int64_t)Y) sum = Y;
    p64(s, o_tot, (uint64_t)sum);
    *q = (int32_t)(uint32_t)sdiv((int64_t)((uint64_t)sum * 25u), (int64_t)r2);
    p32(s, o_q, (uint32_t)*q);
    return 0;
}
static uint32_t f2bits(float f) { union { float f; uint32_t u; } x; x.f = f; return x.u; }
static float bits2f(uint32_t u) { union { float f; uint32_t u; } x; x.u = u; return x.f; }
static uint64_t f2ulz(float f) { return f > 0.0f ? (uint64_t)f : 0u; }
int acq_derive(uint8_t *s, struct acq_derive_ram *ram, struct acq_derive_notes *nt)
{
    int e; int32_t qa, qb; uint64_t tb; int64_t D, R, T1, T2, Q1, Y, X1, sum; uint32_t mode, chb, w8, w12, w16, w20, F0;
    float f; uint32_t pre, s8;
    if (!s || !ram) return ACQ_DV_ERR_IDX;
    if (nt) nt->limit_popup = 0;
    g_div0 = 0;
    if (s[0x14] > 35) return ACQ_DV_ERR_IDX;
    if (s[0x4A] > 13 || s[0x8C] > 13) return ACQ_DV_ERR_IDX;
    tb = tb_entry(s[0x14]); p64(s, 0x18, tb);
    if ((e = vertical(s, 0x4A, 0x4C, 0x50, 0x58, 0x60, 0x68, 0x70, &qa))) return e;
    if ((e = vertical(s, 0x8C, 0x90, 0x94, 0x98, 0xA0, 0xA8, 0xB0, &qb))) return e;
    p16(s, 0x48, 0); { int32_t t = ((s[0x40] == 0 || s[2] == 0) ? qa : qb) + 128; if (t > 227) t = 227; else if (t < 29) t = 29; p16(s, 0x48, (uint32_t)t); }
    mode = s[0]; chb = s[2]; w8 = ram->w8; w12 = ram->w12; w16 = ram->w16; w20 = ram->w20;
    if (mode == 1) {
        if (s[0x41] == 1 && s[0xED] == 0 && s[0xF9] == 0) { s[0x157] = 1; w8 = 32768; w12 = 30000; w16 = 10000; w20 = 12; }
        else { s[0x157] = 0; w8 = 65536; w12 = 60000; w16 = 20000; w20 = 13; }
        ram->w8 = w8; ram->w12 = w12; ram->w16 = w16; ram->w20 = w20;
    }
    if (mode != 0) {
        int fast = chb == 0 ? s[0x14] <= w20 : (chb == 1 ? s[0x14] <= w20 - 1u : 0);
        if (fast) D = (int64_t)ram->clk;
        else if ((int64_t)tb > 1000000) {
            int64_t x = sdiv((int64_t)(tb * 12u), 1000000);
            D = sdiv((int64_t)(uint64_t)(uint32_t)(1000u * w12), x);
        } else {
            int64_t x = sdiv((int64_t)(tb * 12u), 1000), q;
            q = sdiv((int64_t)(uint64_t)(uint32_t)(w12 * 1000u), x); D = (int64_t)((uint64_t)q * 1000u);
        }
        if (chb == 1) D = sdiv(D, 2);
        p64(s, 0xD0, (uint64_t)D);
    }
    D = (int64_t)g64(s, 0xD0);
    s[0xEF] = 0; s[0xF4] = 0;
    R = mulscaled(D, (int64_t)(tb * 12000u));
    if (R < 15) { s[0xEF] = 2; if (nt) nt->limit_popup = 1; }
    else if (R < 300) s[0xEF] = 1;
    else if (chb == 0 ? R <= 1500 : R < 1200) s[0xF4] = 1;
    p32(s, 8, chb == 0 ? w12 : w12 >> 1); p32(s, 0xC, 0); p32(s, 0x10, chb == 0 ? w8 : w8 >> 1);
    if (s[0xEF] == 0) F0 = 10000u;
    else switch (R) { case 15: F0 = 200000u; break; case 24: F0 = 125000u; break; case 30: F0 = 100000u; break; case 60: F0 = 50000u; break;
                      case 75: F0 = 40000u; break; case 120: F0 = 25000u; break; case 150: F0 = 20000u; break; case 240: F0 = 12500u; break; default: F0 = 10000u; }
    p32(s, 0xF0, F0);
    if (mode != 0) s[0xED] = (s[0xF7] == 1 && (int64_t)tb >= 200000000) ? 1 : 0;
    s8 = g32(s, 8);
    X1 = mulscaled(D, (int64_t)g64(s, 0x20));
    sum = sdiv((int64_t)s8, 2) + X1;
    pre = sum <= 0 ? 0u : (sum >= (int64_t)s8 ? s8 : (uint32_t)sum);
    p32(s, 0xD8, pre); p32(s, 0xDC, s8 - pre);
    Q1 = mulscaled(D, (int64_t)tb > 100000 ? (int64_t)(tb * 1000u) : (int64_t)(tb * 100000u));
    if (s[0xEF] == 1) f = bits2f(0x3F800000u);
    else {
        int64_t M = (int64_t)((uint64_t)s8 * 2500u);
        if (M < Q1) f = (float)(int64_t)s8;
        else if ((int64_t)tb <= 100000) f = (float)((double)(uint32_t)Q1 / 2500.0);
        else if ((int64_t)((uint64_t)s8 * 25u) >= Q1) f = (float)((double)(uint32_t)Q1 / 25.0);
        else f = (float)(int64_t)s8;
    }
    p32(s, 0xE4, f2bits(f));
    TR("TR D=%lld R=%lld Q1=%lld X1=%lld s8=%u f=%08X pre=%u\n", (long long)D, (long long)R, (long long)Q1, (long long)X1, s8, f2bits(f), pre);
    {
        uint64_t P1 = tb * 6000u; int cond0 = (mode == 0 && s[0xED] != 0 && s[0xEE] == 0); uint64_t fu; int64_t q, t; uint32_t e0, e2;
        T1 = mulscaled(D, (int64_t)(P1 - g64(s, 0x28)));
        if (cond0) T1 -= (int64_t)(int32_t)g32(s, 0x44); else T1 -= sdiv((int64_t)s8, 2);
        if (s[0xEF] == 1) T1 = sdiv((int64_t)((uint64_t)F0 * (uint64_t)T1), 10000);
        fu = f2ulz(f);
        q = sdiv((int64_t)((uint64_t)T1 * 1000u), (int64_t)fu); TR("TR T1=%lld q=%lld\n", (long long)T1, (long long)q);
        p16(s, 0xE0, q <= 0 ? 0u : (uint32_t)d1000((int32_t)(uint32_t)q + 999));
        T2 = mulscaled(D, (int64_t)(P1 + g64(s, 0x28)));
        T2 -= sdiv((int64_t)s8, 2);
        if (s[0xEF] == 1) T2 = sdiv((int64_t)((uint64_t)F0 * (uint64_t)T2), 10000);
        fu = f2ulz(f * 1000.0f);
        q = sdiv((int64_t)((uint64_t)T2 * 1000u), (int64_t)fu);
        TR("TR T2=%lld q2=%lld\n", (long long)T2, (long long)q); t = 299 - q;
        p16(s, 0xE2, t >= 299 ? 299u : (t <= 150 ? 150u : (uint32_t)t));
        e0 = s[0xE0] | (uint32_t)s[0xE1] << 8; e2 = s[0xE2] | (uint32_t)s[0xE3] << 8;
        if (e0 > e2) { p16(s, 0xE0, e2); e0 = e2; }
        if ((float)(int64_t)s8 < f && e2 >= e0 && !cond0) p32(s, 0xE4, f2bits((float)(int64_t)s8 / (float)(int32_t)(e2 - e0 + 1u)));
        if (s[0x150] != 0) X1 = (int64_t)(P1 + g64(s, 0x20) - g64(s, 0x148)); else X1 = (int64_t)(P1 + g64(s, 0x20) - g64(s, 0x28));
    }
    Y = mulscaled((int64_t)(g64(s, 0xD0) * 1000u), X1);
    p64(s, 0x38, (uint64_t)Y);
    if (s[0xEF] == 1) p32(s, 0x30, (uint32_t)sdiv(sdiv((int64_t)((uint64_t)F0 * (uint64_t)Y), 10000), 1000));
    else {
        int32_t v;
        if ((int64_t)((uint64_t)g32(s, 0xD8) * 1000u) < Y) v = (int32_t)g32(s, 0xD8);
        else if ((int64_t)((int64_t)(int32_t)g32(s, 0xDC) * -1000) >= Y) v = -(int32_t)g32(s, 0xDC);
        else v = d1000((int32_t)(uint32_t)Y);
        p32(s, 0x30, (uint32_t)v);
    }
    s[0x138] = (s[0x11D] != 0 || (s[0x11E] != 0 && (int64_t)tb <= 200)) ? 1 : 0;
    return g_div0 ? ACQ_DV_ERR_DIV0 : 0;   /* the image was updated exactly as stock would (zero quotient); the caller must not treat it as a valid configuration */
}
