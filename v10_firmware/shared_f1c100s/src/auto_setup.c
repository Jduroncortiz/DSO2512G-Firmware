#include "auto_setup.h"
static const uint8_t STEP_IDX[10] = { 8, 7, 6, 5, 4, 9, 10, 11, 12, 13 };                                  /* 0x8002F6DA */
static const uint32_t VT[14] = { 500, 1000, 2000, 5000, 10000, 20000, 50000, 100000, 200000, 500000, 1000000, 2000000, 5000000, 10000000 };   /* 0x8002BD08 */
static int32_t rs32(const uint8_t *p) { return (int32_t)((uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24); }
static void ws32(uint8_t *p, int32_t v) { uint32_t u = (uint32_t)v; p[0] = (uint8_t)u; p[1] = (uint8_t)(u >> 8); p[2] = (uint8_t)(u >> 16); p[3] = (uint8_t)(u >> 24); }
static void ws64(uint8_t *p, int64_t v) { ws32(p, (int32_t)v); ws32(p + 4, (int32_t)(v >> 32)); }
static void z64(uint8_t *p) { for (unsigned i = 0; i < 8; i++) p[i] = 0; }
void auto_apply_pos(uint8_t *s, unsigned ch, int32_t pos, uint8_t b4, uint8_t b5)
{
    unsigned en = ch ? 0xB4 : 0x74, vo = ch ? 0x90 : 0x4C, dst = ch ? 0xA0 : 0x60;
    if (s[en] == 1) { z64(s + dst); return; }
    { int32_t m = (int32_t)(((unsigned)b4 + (unsigned)b5) >> 1) - 0x80; int32_t x = (int32_t)((uint32_t)rs32(s + vo) * (uint32_t)(m - pos)); ws64(s + dst, x / 25); }
}
void auto_entry_pos(uint8_t *s, unsigned ch, uint8_t b4, uint8_t b5, const struct auto_hooks *h)
{
    if (ch == 0) {
        int32_t p = rs32(s + 0x50), o = rs32(s + 0x88);
        auto_apply_pos(s, 0, p - o, b4, b5);
        if (s[0] == 0) { for (unsigned i = 0; i < 8; i++) s[0x28 + i] = s[0x20 + i]; ws32(s + 0x88, o - p); }
        else { z64(s + 0x20); z64(s + 0x28); ws32(s + 0x88, 0); }
        ws32(s + 0x50, 0);
    } else {
        int32_t p = rs32(s + 0x94), o = rs32(s + 0xC8);
        auto_apply_pos(s, 1, p - o, b4, b5);
        if (s[0] != 0) { z64(s + 0x20); z64(s + 0x28); ws32(s + 0xC8, 0); }
        else { for (unsigned i = 0; i < 8; i++) s[0x28 + i] = s[0x20 + i]; ws32(s + 0xC8, o - p + 5); }
        ws32(s + 0x94, 5);
    }
    h->refresh(h->ctx, 0xFF);
}
int auto_zoom_exit(uint8_t *s, struct zoom_state *z, const struct auto_hooks *h)
{
    if (!s[0x145]) return 0;
    if (!z) return -3;
    s[0x145] = 0; ws32(s + 0x78, (int32_t)z->saved_pos_a); ws32(s + 0xB8, (int32_t)z->saved_pos_b); h->refresh(h->ctx, 0xFF);
    return 0;
}
int auto_monitor_step(const uint8_t *s, struct auto_sb *sb, const struct auto_hooks *h)
{
    int r;
    if (s[1] == 4 || !h->timer_expired(h->ctx, AUTO_TMR_MON)) return 0;
    if (sb->mon_sub == 0) {
        uint8_t hi, lo;
        if ((r = h->sel_ch(h->ctx, 0)) || (r = h->ext_read(h->ctx, &hi, &lo))) return r < 0 ? r : -1;
        sb->mon[0] = hi; sb->mon[1] = lo;
        if (s[2] == 1 && s[0x40] == 1) { if (h->sel_ch(h->ctx, 1)) return -1; sb->mon_sub = 1; }
        else { if (h->sel_ch(h->ctx, 0)) return -1; sb->mon_sub = 0; }
    } else if (sb->mon_sub == 1) {
        uint8_t hi, lo;
        if (h->sel_ch(h->ctx, 1) || h->ext_read(h->ctx, &hi, &lo)) return -1;
        sb->mon[2] = hi; sb->mon[3] = lo;
        if (h->sel_ch(h->ctx, 0)) return -1;
        sb->mon_sub = 0;
    } else sb->mon_sub = 0;
    return 0;
}
int auto_vertical_step(uint8_t *s, struct auto_sb *sb, unsigned ch, const struct auto_hooks *h)
{
    const unsigned ro = ch ? 0x8C : 0x4A, po = ch ? 0x94 : 0x50;
    if (sb->vsub == 0) {
        if (h->sel_ch(h->ctx, ch)) return -1;
        if (ch && h->sel_ch(h->ctx, ch)) return -1;                  /* stock CH-B stage selects twice */
        h->timer_set(h->ctx, AUTO_TMR_STAGE, AUTO_STAGE_UNITS); sb->vsub = 1; return 0;
    }
    if (sb->vsub == 1) {
        uint8_t hi, lo; unsigned idx = s[ro], step = sb->step[ch], mid; int32_t pos, ratio, c, ip, fp, diff, sl; int clipped, conv;
        if (!h->timer_expired(h->ctx, AUTO_TMR_STAGE)) return 0;
        if (idx < 1 || idx > 13 || step > 9) return -2;              /* outside the stock tables (stock would read past them) */
        if (h->sel_ch(h->ctx, ch) || h->ext_read(h->ctx, &hi, &lo)) return -1;
        sb->iter++; mid = ((unsigned)hi + lo) >> 1; sb->mid[ch] = (uint16_t)mid;
        ratio = (int32_t)(VT[idx] * 10u / VT[idx - 1]); pos = rs32(s + po);
        c = (int32_t)(((uint32_t)pos + 0x80u) & 0xFFu); if (c > 0xE4) c = 0xE4; else if (c < 0x1C) c = 0x1C;
        ip = hi > c ? (int32_t)(((uint32_t)(hi - c) * (uint32_t)ratio) & 0xFFFFu) : 0;
        fp = lo < c ? (int32_t)(((uint32_t)(c - lo) * (uint32_t)ratio) & 0xFFFFu) : 0;
        clipped = (hi >= 0xE4 || lo <= 0x1C);
        conv = !clipped && (ip > (0xDA - c) * 10 || fp > (c - 0x26) * 10);
        if (!conv && sb->iter == AUTO_ITER_MAX) conv = 1;
        if (!conv) {
            if (step < 9 && clipped) { if (step >= 1 && step <= 4) step--; else if (step == 0) step = 5; else step++; }   /* clipping: toward lower sensitivity */
            else { if (step == 4) return 0; else if (step == 5) step = 0; else if (step > 5) step--; else step++; }        /* fits: toward higher sensitivity */
            if (step > 9) return -2;
            sb->step[ch] = (uint8_t)step; ws32(s + po, 0); s[ro] = STEP_IDX[step]; h->refresh(h->ctx, 0xFF);
            h->timer_set(h->ctx, AUTO_TMR_SETTLE, s[ro] == 9 ? (uint32_t)AUTO_SETTLE_UNITS : (uint32_t)AUTO_SETTLE_UNITS >> 2);
            sb->vsub = 2; return 0;
        }
        sb->iter = 0;
        if (step == sb->prev[ch]) return 1;
        { unsigned fm = hi > 0x80 ? hi : 0x80, im = lo < 0x80 ? lo : 0x80; int32_t span10 = (int32_t)((((fm - im) & 0xFFu) * (uint32_t)ratio)) / 10;
          sb->prev[ch] = (uint8_t)step; diff = (int32_t)hi - (int32_t)lo; sl = (int32_t)mid - 0x80;
          if (diff > 0xD) {
              if (idx > 5 && span10 < 0x8C) {
                  s[ro] = (uint8_t)(idx - 1); sl = (int32_t)((uint32_t)sl * (uint32_t)ratio) / 10;
                  sb->mid[ch] = (uint16_t)((int32_t)((uint32_t)((int32_t)mid - c) * (uint32_t)ratio) / 10 + c);
              }
              ws32(s + po, pos - sl); sb->mid[ch] = (uint16_t)(sb->mid[ch] - sl);
          } }
        sb->vsub = 0;
        if (diff >= 0x19) sb->flag[ch] = 0;
        else { sb->flag[ch] = 1; if (s[ro] <= 5 && mid > 0x6C && mid < 0x94) { sb->step[ch] = 0; s[ro] = STEP_IDX[0]; } }
        h->refresh(h->ctx, 0xFF); return 1;
    }
    if (sb->vsub == 2 && h->timer_expired(h->ctx, AUTO_TMR_SETTLE)) sb->vsub = 0;
    return 0;
}
int auto_tbb_step(uint8_t *s, struct auto_sb *sb, const struct auto_hooks *h)
{
    struct auto_tb_state *t = &sb->tb;
    if (t->state == 0) {
        t->saved40 = s[0x40]; t->saved43 = s[0x43]; s[0x40] = 1; s[0x43] = 1; s[0x48] = (uint8_t)sb->mid[1]; s[0x49] = (uint8_t)(sb->mid[1] >> 8);
        if (h->set_trigger(h->ctx) || h->sel_ch(h->ctx, 1)) return -1;
        h->timer_set(h->ctx, AUTO_TMR_STAGE, AUTO_SETTLE_UNITS); t->state = 1; return 0;
    }
    if (t->state != 1) return 0;
    if (!h->timer_expired(h->ctx, AUTO_TMR_STAGE)) return 0;
    {
        uint32_t v = 0, q; unsigned idx;
        if (h->sel_ch(h->ctx, 1) || h->counter_read(h->ctx, &v)) return -1;
        s[0x43] = t->saved43; s[0x40] = t->saved40; t->state = 0;
        if (v <= 1u) return 1;
        q = 200000000u / v; q >>= 2;
        for (idx = 3; idx < 0x17u; idx++) if ((int64_t)q - (int64_t)zoom_auto_tb_ns(idx) < 0) break;
        s[0x14] = (uint8_t)idx; h->refresh(h->ctx, 0xFF); return 1;
    }
}
struct bridge { const struct auto_hooks *h; int err; };
static void b_trig(void *c) { struct bridge *b = c; if (b->h->set_trigger(b->h->ctx)) b->err = -1; }
static void b_sel0(void *c) { struct bridge *b = c; if (b->h->sel_ch(b->h->ctx, 0)) b->err = -1; }
static void b_tset(void *c, uint32_t u) { struct bridge *b = c; b->h->timer_set(b->h->ctx, AUTO_TMR_STAGE, u); }
static int b_texp(void *c) { struct bridge *b = c; return b->h->timer_expired(b->h->ctx, AUTO_TMR_STAGE); }
static int b_ctr(void *c, uint32_t *v) { struct bridge *b = c; return b->h->counter_read(b->h->ctx, v); }
static void b_ref(void *c, unsigned a) { struct bridge *b = c; b->h->refresh(b->h->ctx, a); }
static int tba(uint8_t *s, struct auto_sb *sb, const struct auto_hooks *h)
{
    struct bridge b; struct auto_tb_hooks th; int r; b.h = h; b.err = 0;
    th.set_trigger = b_trig; th.sel_ch0 = b_sel0; th.timer_set = b_tset; th.timer_expired = b_texp; th.counter_read = b_ctr; th.refresh = b_ref; th.ctx = &b;
    sb->tb.saved48 = sb->mid[0];                                     /* stock sb[0x12]: written by the CH-A vertical stage */
    r = auto_tb_step(s, &sb->tb, &th);
    return b.err ? b.err : r;
}
static void rec(const struct auto_hooks *h, unsigned ch, uint8_t *b4, uint8_t *b5) { h->rec_bytes(h->ctx, ch, b4, b5); }
static void start(uint8_t *s, struct auto_sb *sb, const struct auto_hooks *h)
{
    uint8_t b4, b5;
    s[1] = 4; s[0x131] = 0; sb->tb.state = 0; sb->disp = 0; sb->vsub = 0; s[0] = 1; s[0xF7] = 1; s[0xE8] = 1; s[0x41] = 0;
    sb->step[0] = sb->step[1] = sb->prev[0] = sb->prev[1] = sb->iter = 0;
    s[0x14] = sb->init_tb; s[0x4A] = 8; ws32(s + 0x50, 0); z64(s + 0x60);
    rec(h, 0, &b4, &b5); auto_entry_pos(s, 0, b4, b5, h);
    if (s[2] == 1) { s[0x8C] = 8; ws32(s + 0xA0, 0); ws32(s + 0x94, 0); ws32(s + 0xA4, 0); rec(h, 1, &b4, &b5); auto_entry_pos(s, 1, b4, b5, h); }
    z64(s + 0x20); z64(s + 0x28);
    h->refresh(h->ctx, 0xFF);
    h->timer_set(h->ctx, AUTO_TMR_TOTAL, AUTO_TOTAL_UNITS); h->timer_set(h->ctx, AUTO_TMR_STAGE, AUTO_STAGE_UNITS); h->timer_set(h->ctx, AUTO_TMR_SETTLE, AUTO_SETTLE_INIT_UNITS);
    h->event(h->ctx, AUTO_EV_STARTED);
}
int auto_key(uint8_t *s, struct auto_sb *sb, uint32_t key, struct zoom_state *z, const struct auto_hooks *h)
{
    int r; uint8_t b4, b5;
    if ((key == AUTO_KEY_START || (key == AUTO_KEY_START_HOLD && s[0x131] == 0)) && s[1] == 1) {
        if ((r = auto_zoom_exit(s, z, h))) return r;
        if (key == AUTO_KEY_START_HOLD) s[0x142] = 1;
        start(s, sb, h); return 0;
    }
    if (s[1] != 4) return 0;
    if (s[0x142] == 0 && (h->timer_expired(h->ctx, AUTO_TMR_TOTAL) || key == AUTO_KEY_CANCEL)) {      /* stock continues into one more stage step; native stops here */
        if (key == AUTO_KEY_CANCEL) h->refresh(h->ctx, AUTO_KEY_CANCEL);
        s[1] = 1; h->event(h->ctx, key == AUTO_KEY_CANCEL ? AUTO_EV_CANCELLED : AUTO_EV_TIMEOUT); return 0;
    }
    switch (sb->disp) {
    case AUTO_ST_VA:
        if ((r = auto_vertical_step(s, sb, 0, h)) <= 0) return r;
        if (s[2] == 1) sb->disp = AUTO_ST_VB; else if (sb->flag[0]) { s[0x14] = 0x10; sb->disp = AUTO_ST_FINISH; } else sb->disp = AUTO_ST_TBA;
        return 0;
    case AUTO_ST_VB:
        if ((r = auto_vertical_step(s, sb, 1, h)) <= 0) return r;
        sb->disp = !sb->flag[0] ? AUTO_ST_TBA : !sb->flag[1] ? AUTO_ST_TBB : AUTO_ST_FINISH; return 0;
    case AUTO_ST_TBA:
        if ((r = tba(s, sb, h)) <= 0) return r;
        if (s[2] != 1) { sb->disp = AUTO_ST_FINISH; return 0; }
        rec(h, 0, &b4, &b5);
        if ((int)b4 - (int)b5 > 0x28) { s[0x40] = 0; sb->disp = AUTO_ST_FINISH; } else sb->disp = AUTO_ST_TBB;
        return 0;
    case AUTO_ST_TBB:
        if ((r = auto_tbb_step(s, sb, h)) <= 0) return r;
        sb->disp = AUTO_ST_FINISH; rec(h, 1, &b4, &b5);
        if ((int)b4 - (int)b5 > 0x28) s[0x40] = 1;
        return 0;
    case AUTO_ST_FINISH:
        if (s[0x142]) { sb->disp = AUTO_ST_HOLD; h->timer_set(h->ctx, AUTO_TMR_STAGE, AUTO_HOLD_UNITS); return 0; }
        sb->disp = 0; s[1] = 1;
        rec(h, 0, &b4, &b5); auto_apply_pos(s, 0, rs32(s + 0x50), b4, b5);
        rec(h, 1, &b4, &b5); auto_apply_pos(s, 1, rs32(s + 0x94), b4, b5);
        h->refresh(h->ctx, 0xFF); h->event(h->ctx, AUTO_EV_DONE); return 0;
    case AUTO_ST_HOLD:
        if (h->timer_expired(h->ctx, AUTO_TMR_STAGE)) { sb->disp = 0; sb->tb.state = 0; sb->vsub = 0; sb->iter = 0; }
        return 0;
    default: return 0;
    }
}
