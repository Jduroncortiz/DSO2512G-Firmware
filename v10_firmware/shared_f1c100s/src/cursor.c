#include "cursor.h"
void cursor_init(struct cur_state *c)
{
    c->vis = CUR_VIS_OFF; c->ch = 0; c->sel = CUR_V1; c->v[0] = 160; c->v[1] = 96; c->t[0] = 100; c->t[1] = 200;   /* +-2 divisions of 32 codes... defaults are display geometry only */
}
static int shown(const struct cur_state *c, unsigned k) { return k < 2 ? (c->vis & CUR_VIS_V) != 0 : (c->vis & CUR_VIS_T) != 0; }
int cursor_vis(struct cur_state *c, int dir)
{
    if (dir != 1 && dir != -1) return CUR_ERR_LIMIT;
    c->vis = (uint8_t)((c->vis + (dir > 0 ? 1 : 3)) & 3u);
    if (!shown(c, c->sel)) { for (unsigned k = 0; k < 4; k++) if (shown(c, k)) { c->sel = (uint8_t)k; break; } }
    return CUR_OK;
}
int cursor_select(struct cur_state *c, int dir)
{
    unsigned s = c->sel;
    if (!c->vis) return CUR_ERR_HIDDEN;
    for (unsigned i = 0; i < 4; i++) { s = (s + (dir > 0 ? 1u : 3u)) & 3u; if (shown(c, s)) { c->sel = (uint8_t)s; return CUR_OK; } }
    return CUR_ERR_HIDDEN;
}
int cursor_channel(struct cur_state *c, int dir, int chb_present)
{
    (void)dir;
    if (!chb_present) { if (c->ch) c->ch = 0; return CUR_ERR_CH; }
    c->ch ^= 1u; return CUR_OK;
}
int cursor_move(struct cur_state *c, int dir, unsigned step)
{
    int v;
    if ((dir != 1 && dir != -1) || !step || step > 50u) return CUR_ERR_LIMIT;
    if (!shown(c, c->sel)) return CUR_ERR_HIDDEN;
    if (c->sel < 2) {                                                   /* voltage cursor: code 1..254 (rows 1..254, the range wf_rows() can draw) */
        v = (int)c->v[c->sel] + dir * (int)step; if (v < 1 || v > 254) return CUR_ERR_LIMIT; c->v[c->sel] = (uint8_t)v;
    } else {
        v = (int)c->t[c->sel - 2u] + dir * (int)step; if (v < 0 || v >= (int)CUR_COLS) return CUR_ERR_LIMIT; c->t[c->sel - 2u] = (uint16_t)v;
    }
    return CUR_OK;
}
int cursor_eval(const struct cur_state *c, const struct cur_geom *g, struct cur_out *o)
{
    int64_t lr; unsigned k;
    if (!c || !g || !o) return CUR_ERR_LIMIT;
    o->v_ok = o->t_ok = o->inv_ok = 0; o->dv_in_uv = o->dv_tip_uv = o->dt_ps = o->inv_mhz = 0;
    for (k = 0; k < 2; k++) { o->v_in_uv[k] = o->v_tip_uv[k] = o->t_ps[k] = 0; }
    if (g->vdiv_uv > 0 && g->probe_x > 0 && g->probe_x <= 1000u && g->pos_uv <= 100000000LL && g->pos_uv >= -100000000LL) {
        lr = g->vdiv_uv / 25;                                                                   /* exact for every stock range (CAL-01 F-table) */
        for (k = 0; k < 2; k++) { o->v_in_uv[k] = lr * ((int64_t)c->v[k] - 128) - g->pos_uv; o->v_tip_uv[k] = o->v_in_uv[k] * (int64_t)g->probe_x; }
        o->dv_in_uv = o->v_in_uv[1] - o->v_in_uv[0]; o->dv_tip_uv = o->v_tip_uv[1] - o->v_tip_uv[0]; o->v_ok = 1;
    }
    if (g->timing_ok && g->tb_ns > 0 && g->tb_ns <= 50000000000ull) {
        int64_t per = (int64_t)g->tb_ns * 40;                                                   /* ps per column = tb/25 */
        for (k = 0; k < 2; k++) o->t_ps[k] = ((int64_t)c->t[k] - 150) * per;
        o->dt_ps = o->t_ps[1] - o->t_ps[0]; o->t_ok = 1;
        if (o->dt_ps != 0) { int64_t d = o->dt_ps < 0 ? -o->dt_ps : o->dt_ps; o->inv_mhz = 1000000000000000LL / d; o->inv_ok = 1; }
    }
    return CUR_OK;
}
