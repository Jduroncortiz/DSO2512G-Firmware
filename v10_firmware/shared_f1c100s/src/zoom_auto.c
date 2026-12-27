#include "zoom_auto.h"
uint64_t zoom_auto_tb_ns(unsigned i) { static const uint8_t m[3] = { 1, 2, 5 }; uint64_t p = 1; for (unsigned k = 0; k < i / 3u; k++) p *= 10u; return p * m[i % 3u]; }
static void w32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }
static uint32_t r32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
uint32_t zoom_key(uint8_t *s, struct zoom_state *z, uint32_t key, const struct zoom_hooks *h)
{
    if (key != ZOOM_KEY) return key;                                             /* 0x8002239C: bxne lr */
    if (s[0x145]) {                                                              /* leave: restore the saved positions */
        s[0x145] = 0; w32(s + 0x78, z->saved_pos_a); w32(s + 0xB8, z->saved_pos_b); h->refresh(h->ctx, 0xFF); return 0;
    }
    if (s[0xF9] || s[0x10D] || s[0x10E] || s[0x13B]) return key;                 /* declined silently */
    {
        unsigned mode = s[0], tb = z->tb_idx;
        int ok = s[0xED] == 0 && ((mode == 1 && tb <= 0x18u) || (mode != 1 && mode != 2 && tb >= 0xCu && tb <= 0x18u));
        if (!ok) { h->popup_limit(h->ctx); return 0; }
    }
    s[0x145] = 1; z->saved_pos_a = r32(s + 0x78); z->saved_pos_b = r32(s + 0xB8); w32(s + 0x78, 0); w32(s + 0xB8, 0);
    if (s[0x14] < 0xC) s[0x14] = 0xC;
    s[0x144] = (uint8_t)(s[0x14] - 3u); w32(s + 0x148, 0); w32(s + 0x14C, 0);
    for (unsigned i = 0; i < 8; i++) s[0x28 + i] = 0;
    h->refresh(h->ctx, 0xFF); z->s18_mirror = r32(s + 0x18);
    return 0;
}
int auto_tb_step(uint8_t *s, struct auto_tb_state *st, const struct auto_tb_hooks *h)
{
    if (st->state == 0) {
        st->saved40 = s[0x40]; st->saved43 = s[0x43]; s[0x40] = 0; s[0x43] = 1; s[0x48] = (uint8_t)st->saved48; s[0x49] = (uint8_t)(st->saved48 >> 8);
        h->set_trigger(h->ctx); h->sel_ch0(h->ctx); h->timer_set(h->ctx, 0x30D40u); st->state = 1; return 0;
    }
    if (st->state != 1) return 0;
    if (!h->timer_expired(h->ctx)) return 0;
    {
        uint32_t v = 0, q; unsigned idx; int r;
        h->sel_ch0(h->ctx);
        if ((r = h->counter_read(h->ctx, &v))) return r;
        s[0x43] = st->saved43;
        if (v <= 1u) { s[0x40] = st->saved40; s[0x14] = 0xE; h->refresh(h->ctx, 0xFF); st->state = 0; return 1; }
        q = 200000000u / v; q >>= 2;
        for (idx = 3; idx < 0x17u; idx++) if ((int64_t)q - (int64_t)zoom_auto_tb_ns(idx) < 0) break;
        s[0x14] = (uint8_t)idx; h->refresh(h->ctx, 0xFF); st->state = 0; return 1;
    }
}
int zoom_pan(uint8_t *s, uint64_t main_tb, int dir)
{
    uint64_t u = 0; int64_t cur, lim, step, nv; uint64_t tbz;
    if (!s || (dir != 1 && dir != -1) || !s[0x145] || s[0x144] > 35u || main_tb == 0) return ZOOM_PAN_NA;
    tbz = zoom_auto_tb_ns(s[0x144]);
    if (main_tb <= tbz || main_tb > 500000000000ull) return ZOOM_PAN_NA;                      /* the zoom window must be narrower than the main span */
    lim = (int64_t)(main_tb - tbz) * 6000; step = (int64_t)tbz * (s[0x140] == 1 ? 40 : 100);       /* ps; stock key handler 0x800145B8: tbz*1000/10 (tbz*1000/25 while s[0x140]==1); clamp half-span (main-zoom)*6000 */
    for (int i = 7; i >= 0; i--) u = u << 8 | s[0x148 + i];
    cur = (int64_t)u;
    if ((dir > 0 && cur >= lim) || (dir < 0 && cur <= -lim)) return ZOOM_PAN_LIMIT;
    nv = cur + dir * step; if (nv > lim) nv = lim; else if (nv < -lim) nv = -lim;
    for (int i = 0; i < 8; i++) s[0x148 + i] = (uint8_t)((uint64_t)nv >> (8 * i));
    return 0;
}
