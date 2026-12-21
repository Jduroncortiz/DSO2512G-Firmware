#include "fast_interp.h"
extern const int16_t fi_interp_tab_b[775] __attribute__((weak));   /* stock 0x8002BFB6, generated locally */
int fi_table_b_present(void) { const int16_t *volatile p = fi_interp_tab_b; return p != 0; }   /* weak symbol: null when the stock-derived table was not generated */
static const uint32_t ladder[8] = { 200000, 125000, 100000, 50000, 40000, 25000, 20000, 12500 };
static const uint16_t cnt[8]    = { 15, 24, 30, 60, 75, 120, 150, 240 };   /* stock 0x8002BBA4 (u16, stride 4) */
int fi_geometry(uint32_t ns, uint32_t *u, uint32_t *base)
{
    if (!ns || !u || !base) return FI_ERR_ARG;
    *u = 1000000u / ns; *base = 0x14Bu;
    for (unsigned i = 0; i < 8; i++) if (ladder[i] == ns) { *base = (uint32_t)cnt[i] + 0x1Fu; break; }
    return FI_OK;
}
int fi_pick_table(const struct fi_cfg *c)
{
    if (c->ns <= 0x4E20u && 200000000u < c->clk) return 0;
    if (c->run) return 1;
    if (!c->chb) { if (c->rate - (int64_t)c->clk < 0) return 0; }
    return (c->rate - (int64_t)(c->clk >> 1)) >= 0 ? 1 : 0;
}
static int16_t coefA(unsigned p, unsigned k)
{
    uint32_t w1 = ((2u * p + 1u) * 65536u + 50u) / 100u;       /* round((2p+1)*32768/50) */
    return k == 14 ? (int16_t)(32768u - w1) : k == 15 ? (int16_t)w1 : 0;
}
int fi_resample(const uint8_t *in, uint32_t n, uint32_t ns, int table, uint8_t *out, uint16_t *nout)
{
    float step, acc; uint16_t r8 = 1, r6 = 0;
    if (!in || !out || !nout || !ns || (table && !fi_table_b_present())) return table ? FI_ERR_TABLE : FI_ERR_ARG;
    step = (float)(250000.0 / (double)ns); acc = step; *nout = 0;
    for (uint16_t r4 = 0; r4 < (uint16_t)n; r4++) {
        for (uint16_t r5 = 0; r5 < FI_PHASES; r5++, r8 = (uint16_t)(r8 + 1)) {
            if (r8 != (uint16_t)(uint32_t)acc) continue;
            acc = acc + step;
            int32_t d = 0;
            for (unsigned k = 0; k < FI_TAPS; k++) d += (int32_t)(table ? fi_interp_tab_b[r5 * FI_TAPS + k] : coefA(r5, k)) * (int32_t)in[(uint16_t)(r4 + k)];
            if (d < 0) d = 0; else if (d > 0x7F8000) d = 0x7F8000;
            out[r6] = (uint8_t)(d >> 15); r6 = (uint16_t)(r6 + 1);
            if (r6 == FI_OUT_MAX) { *nout = r6; return FI_OK; }
        }
    }
    *nout = r6; return FI_OK;
}
static int32_t sext16(uint32_t v) { return (int32_t)(int16_t)(uint16_t)v; }
static int probe(const struct fi_cfg *c, struct fi_state *st, struct fi_work *w, fi_fetch_fn f, void *x)
{
    const int32_t hc = c->run ? c->level : c->level_stop;
    int32_t lo = sext16((uint32_t)hc - 2u), hi = sext16((uint32_t)hc + 2u), start; uint32_t u = st->u, cntp = 0x1Fu + 2u * u; int r;
    if (lo < 0xA) lo = 0xA;
    if (hi > 0xF0) hi = 0xF0;
    if (lo > hi) lo = hi;
    start = c->head - (int32_t)u - 0xF; if (start < 0) start += c->size;
    if (cntp > FI_RAW_MAX || start < 0) return FI_ERR_ARG;
    if ((r = f(x, w->rawa, (uint32_t)start, cntp, c->trig_b ? 1u : 0u))) return FI_ERR_FETCH;
    st->off4 = (uint32_t)(((uint64_t)(uint32_t)(c->ns * u) * 0xD1B71759u) >> 32) >> 14; st->trig_found = 0;
    if ((r = fi_resample(w->rawa, (2u * u) & 0xFFFFu, c->ns, fi_pick_table(c), w->outa, &w->nout[0]))) return r;
    uint32_t sb = (uint32_t)(((uint64_t)((uint32_t)(c->ns * u) << 1) * 0xD1B71759u) >> 32) >> 13;
    if (sb <= 1) return FI_OK;
    if (sb > w->nout[0]) return FI_ERR_SHORT;
    int prev = (int32_t)w->outa[0] > (int32_t)c->level, cur = 0;
    for (uint32_t i = 1; i < sb; i++) {
        int32_t v = w->outa[i];
        if (v >= hi) cur = 1; else if (lo >= v) cur = 0;
        if (((c->slope | (uint32_t)prev) == 0 && cur == 1) || (c->slope == 1 && prev == 1 && cur == 0)) { st->off4 = i; st->trig_idx = (int32_t)i; st->trig_found = 1; break; }   /* stock returns at the FIRST qualifying index (0x800106FC) */
        prev = cur;
    }
    return FI_OK;
}
int fi_run(const struct fi_cfg *c, struct fi_state *st, struct fi_work *w, fi_fetch_fn f, void *x)
{
    uint32_t u, base, n, count; int r, tab; int64_t q, rem;
    if (!c || !st || !w || !f) return FI_ERR_ARG;
    w->nout[0] = w->nout[1] = 0; w->nraw = 0;
    if ((r = fi_geometry(c->ns, &u, &base))) return r;
    st->u = u;
    if ((r = probe(c, st, w, f, x))) return r;
    count = (base + 2u * u) & 0xFFFFu; n = (count - 0x1Fu) & 0xFFFFu;
    if (count > FI_RAW_MAX || count < 0x1Fu || c->size <= 0) return FI_ERR_ARG;
    q = c->s38 / 1000; rem = c->s38 % 1000;
    int32_t pos;
    if (c->s38 > 0) { pos = (int32_t)(q + (rem > 0 ? 1 : 0)); st->adj0 = rem ? (uint32_t)(1000 - (int32_t)rem) : 0u; }
    else { pos = (int32_t)q; st->adj0 = (uint32_t)((-c->s38) % 1000); }
    pos = c->head - pos;
    if (pos < 0) pos += c->size; else if (c->size <= pos) pos -= c->size;
    pos = pos - (int32_t)u - 0xF; if (pos < 0) pos += c->size;
    if (pos < 0) return FI_ERR_ARG;
    if (f(x, w->rawa, (uint32_t)pos, count, 0)) return FI_ERR_FETCH;
    if (c->chb && f(x, w->rawb, (uint32_t)pos, count, 1)) return FI_ERR_FETCH;
    w->nraw = (uint16_t)count; tab = fi_pick_table(c);
    if ((r = fi_resample(w->rawa, n, c->ns, tab, w->outa, &w->nout[0]))) return r;
    if (c->chb && (r = fi_resample(w->rawb, n, c->ns, tab, w->outb, &w->nout[1]))) return r;
    {   uint32_t off = st->off4 + (uint32_t)(((uint64_t)(uint32_t)(st->adj0 * c->ns) * 0x6B5FCA6Bu) >> 32 >> 22), ex = 0;
        if (off + FI_COLS > w->nout[0]) return FI_ERR_SHORT;
        for (uint32_t i = 0; i < FI_COLS; i++) w->outa[i] = w->outa[i + off];
        if (c->chb) {
            if (c->tb64 == 10) ex = 10; else if (c->tb64 == 20) ex = 4; else if (c->tb64 == 50) ex = 2;
            if (off + ex + FI_COLS > w->nout[1]) return FI_ERR_SHORT;
            for (uint32_t i = 0; i < FI_COLS; i++) w->outb[i] = w->outb[i + off + ex];
        }
    }
    st->frame = (st->frame + 1u == 10u) ? 0u : st->frame + 1u;
    return FI_OK;
}
