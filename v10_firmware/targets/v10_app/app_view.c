/* Display for the V10 application (R13): graticule + CH-A/CH-B waveform columns from the display records built by the native waveform pipeline (wf.c: stock
 * column selection, spike filter, row conversion 255-code). Drawn ONLY when the last acquisition was valid (a->wf_valid); a failed/absent acquisition never shows a trace.
 * RAW 8-bit codes: NO calibrated voltage axis. Colours, graticule geometry and the trigger marker position are NATIVE choices (stock drawing routine not recovered). */
#include "app.h"
#include "zoom_auto.h"
#include "gfx.h"
#define PX 10
#define PY 26
#define PW 300
#define PH 160      /* 12 x 8 divisions of 25 x 20 px: NATIVE layout (stock LCD mapping not recovered); stock rows 0..255 are scaled to PH */
static char *u32s(char *o, uint32_t v) { char t[11]; int n = 0; do { t[n++] = (char)('0' + v % 10u); v /= 10u; } while (v); while (n) *o++ = t[--n]; return o; }
static char *s32s(char *o, int32_t v) { if (v < 0) { *o++ = '-'; return u32s(o, (uint32_t)0 - (uint32_t)v); } return u32s(o, (uint32_t)v); }
static char *cat(char *o, const char *s) { while (*s) *o++ = *s++; return o; }
/* Horizontal scale label from the reconstructed derivation: time/div from the stock timebase table (s[0x18]) and sample rate s[0xD0]. Raw codes stay unscaled vertically. */
static char *scale_txt(char *o, const struct app *a)
{
    uint64_t tb = (uint64_t)a->img[0x18] | (uint64_t)a->img[0x19] << 8 | (uint64_t)a->img[0x1A] << 16 | (uint64_t)a->img[0x1B] << 24 | (uint64_t)a->img[0x1C] << 32;
    uint32_t d = a->set.rate_d; const char *u = "NS";
    if (tb >= 1000000000ull) { tb /= 1000000000ull; u = "S"; } else if (tb >= 1000000ull) { tb /= 1000000ull; u = "MS"; } else if (tb >= 1000ull) { tb /= 1000ull; u = "US"; }
    o = u32s(o, (uint32_t)tb); o = cat(o, u); o = cat(o, "/DIV ");
    if (d >= 1000000u) { o = u32s(o, d / 1000000u); *o++ = '.'; *o++ = (char)('0' + (d / 100000u) % 10u); o = cat(o, "MHZ"); }
    else { o = u32s(o, d / 1000u); o = cat(o, "KHZ"); }
    return o;
}
static int fm_q16(uint32_t b, uint32_t *q) { uint32_t e = (b >> 23) & 0xFFu, m = (b & 0x7FFFFFu) | 0x800000u; int sh; if ((b >> 31) || !e || e == 0xFFu) return -1; sh = (int)e - 127 - 7; *q = sh >= 0 ? (sh > 8 ? 0xFFFFFFFFu : m << sh) : (-sh > 24 ? 0u : m >> -sh); return *q ? 0 : -1; }   /* fm in Q16 */
static char *volt_txt(char *o, int64_t uv) { if (uv >= 1000000) { o = u32s(o, (uint32_t)(uv / 1000000)); return cat(o, "V"); } o = u32s(o, (uint32_t)(uv / 1000)); return cat(o, "MV"); }
static int64_t pmul(const struct app *a, int ch) { uint8_t v = a->img[ch ? 0xB5 : 0x75]; return v == 1 ? 10 : v == 2 ? 100 : 1; }   /* R18: stock display formatter 0x8001A600 field 1 -> x10, 2 -> x100; display only, never applied twice */
static char *ptag(char *o, const struct app *a, int ch) { uint8_t v = a->img[ch ? 0xB5 : 0x75]; return cat(o, v == 1 ? "[10X]" : v == 2 ? "[100X]" : ""); }
/* One trace panel: graticule frame + CH-A/CH-B columns from display records (stock row 0..255 scaled to the panel height). R24: used for the main view and the zoom second view. */
static int draw_panel(const struct lcd_backend *b, int py, int ph, const struct wf_rec *ra, const struct wf_rec *rb, int chb, unsigned first, unsigned last, const uint16_t *col)
{
    int r, dx, dy;
    if ((r = lcd_fill_rect(b, PX, py, PW, ph, 0x0000))) return r;
    for (dx = 0; dx <= 12; dx++) if ((r = gfx_vline(b, PX + (dx == 12 ? PW - 1 : dx * 25), py, ph, dx == 6 ? 0x5ACB : 0x2104))) return r;
    for (dy = 0; dy <= 8; dy++) if ((r = gfx_hline(b, PX, py + (dy == 8 ? ph - 1 : dy * (ph / 8)), PW, dy == 4 ? 0x5ACB : 0x2104))) return r;
    if ((r = gfx_rect(b, PX - 1, py - 1, PW + 2, ph + 2, 0x7BEF))) return r;
    for (int ch = 0; ch < (chb ? 2 : 1); ch++) {
        const struct wf_rec *rec = ch ? rb : ra;
        for (unsigned x = first; x <= last && x < WF_COLS; x++) {
            int y0 = py + (int)rec->row_hi[x] * ph / 256, y1 = py + (int)rec->row_lo[x] * ph / 256;
            if (y1 < y0) y1 = y0;
            if ((r = gfx_vline(b, PX + (int)x, y0, y1 - y0 + 1, col[ch]))) return r;
        }
    }
    return 0;
}
/* R25 zoom window indicator (stock 0x8002217C, S): half width w = tab[s[0x144]] * 150 / D columns, centre 150 + off, off = (s[0x148] / 1000) * 25 / D columns, D = low word of s[0x18]
 * saved when zoom was entered (0x800224C0 -> [0x8009E320]), tab = the 1-2-5 ns ladder. Stock shades everything OUTSIDE [150+off-w, 150+off+w] on the main waveform (colour 0x1F, y 0x12, h 0x64); the native
 * layout draws the two window edges instead. The unit of s[0x148] (ps) is an inference (I) from the arithmetic; the native firmware has no zoom pan key, so off is 0 in practice. */
int app_view_zoom_window(const struct app *a, int *l, int *rr)
{
    const uint8_t *s = a->img; uint64_t off64 = 0; int64_t off; int64_t D = (int64_t)a->zst.s18_mirror, w;
    if (D <= 0 || s[0x144] > 0x1Fu) return -1;
    for (int i = 7; i >= 0; i--) off64 = off64 << 8 | s[0x148 + i];
    off = (int64_t)off64 / 1000 * 25 / D;
    w = (int64_t)zoom_auto_tb_ns(s[0x144]) * 150 / D;
    if (off < -300 || off > 300 || w > 300) return -1;
    *l = 150 + (int)off - (int)w; *rr = 150 + (int)off + (int)w; if (*l < 0) *l = 0; if (*rr > (int)PW - 1) *rr = (int)PW - 1;
    return 0;
}
/* FW-DEV-02 cursor overlay on a main-view panel: display-space lines (code c -> row 255-c, same scaling as the trace), selected cursor brighter. Pure drawing: no state change. */
static int draw_cursors(const struct app *a, const struct lcd_backend *b, int py, int ph)
{
    int r; const struct cur_state *c = &a->cur;
    for (unsigned k = 0; k < 4; k++) {
        uint16_t col = k == c->sel ? 0xFFFF : 0xFC10;
        if (k < 2 && (c->vis & CUR_VIS_V)) { if ((r = gfx_hline(b, PX, py + (255 - (int)c->v[k]) * ph / 256, PW, col))) return r; }
        else if (k >= 2 && (c->vis & CUR_VIS_T)) { if ((r = gfx_vline(b, PX + (int)c->t[k - 2u], py, ph, col))) return r; }
    }
    return 0;
}
static int draw_cursor_text(const struct app *a, const struct lcd_backend *b)
{
    struct cur_geom g; struct cur_out q; char m[64], t[20], *o = m; int y = PY + PH - 34, r;
    if (!a->cur.vis || app_cursor_geom(a, &g) || cursor_eval(&a->cur, &g, &q)) return 0;
    o = cat(o, a->cur.ch ? "CUR B " : "CUR A "); o = cat(o, "NOMINAL");
    if (a->cur.vis & CUR_VIS_V) { if (q.v_ok) { o = cat(o, " DV "); meas_fmt_uv(t, q.dv_tip_uv); o = cat(o, t); } else o = cat(o, " DV N/A"); }
    *o = 0; if ((r = gfx_text(b, PX + 4, y, m, 1, 0xFFFF, 0x0000)) < 0) return r;
    o = m;
    if (a->cur.vis & CUR_VIS_T) { if (q.t_ok) { o = cat(o, "DT "); meas_fmt_ps(t, q.dt_ps); o = cat(o, t); if (q.inv_ok) { o = cat(o, " 1/DT "); meas_fmt_mhz(t, q.inv_mhz); o = cat(o, t); } } else o = cat(o, "DT N/A"); }
    *o = 0; if (m[0] && (r = gfx_text(b, PX + 4, y + 9, m, 1, 0xFFFF, 0x0000)) < 0) return r;
    return 0;
}
static int draw_wave(const struct app *a, const struct lcd_backend *b)
{
    int r; static const uint16_t colv[2] = { 0xFFE0, 0x07FF }, cold[2] = { 0x7BEF, 0x4A69 }, colz[2] = { 0xAFE5, 0x7FFF }; const uint16_t *col = a->wf_epoch == a->set_epoch ? colv : cold;   /* retained (stale-settings) traces are dimmed */
    const unsigned first = (unsigned)(a->img[0xE0] | a->img[0xE1] << 8), last = (unsigned)(a->img[0xE2] | a->img[0xE3] << 8);
    const int zoom = a->img[0x145] != 0 && a->zoom_valid && a->zoom_epoch == a->set_epoch && a->wf_valid;
    if (!a->wf_valid) {
        if ((r = draw_panel(b, PY, PH, &a->wfa, &a->wfb, 0, 1, 0, col))) return r;
        return gfx_text(b, PX + 8, PY + 8, a->wf_err == APP_ERR_LIMIT ? "LIMIT: NO WAVEFORM" : a->wf_err ? "NO VALID WAVEFORM" : "WAITING FOR TRIGGER", 1, 0xFD20, 0x0000) < 0 ? -1 : 0;
    }
    if (zoom) {                                                                                        /* R24 native layout: main view above, zoom second view (stock 0x80022278 record set) below */
        const int h = 76;
        if ((r = draw_panel(b, PY, h, &a->wfa, &a->wfb, a->img[2] != 0, first, last, col))) return r;
        if ((r = draw_cursors(a, b, PY, h))) return r;
        { int zl, zr; if (!app_view_zoom_window(a, &zl, &zr)) { if ((r = gfx_vline(b, PX + zl, PY, h, 0x5C1F)) || (r = gfx_vline(b, PX + zr, PY, h, 0x5C1F))) return r; } }
        if ((r = draw_panel(b, PY + h + 8, h, &a->zwfa, &a->zwfb, a->img[2] != 0, 0, WF_COLS - 1, colz))) return r;
        if ((r = gfx_text(b, PX + 4, PY + 2, "MAIN", 1, 0xFFFF, 0x0000)) < 0) return r;
        return gfx_text(b, PX + 4, PY + h + 10, "ZOOM", 1, 0xAFE5, 0x0000) < 0 ? -1 : 0;
    }
    if ((r = draw_panel(b, PY, PH, &a->wfa, &a->wfb, a->img[2] != 0, first, last, col))) return r;
    if ((r = draw_cursors(a, b, PY, PH)) || (r = draw_cursor_text(a, b))) return r;
    if (a->img[0x145]) { if ((r = gfx_text(b, PX + 4, PY + PH - 22, a->zoom_err ? "ZOOM: NO SECOND VIEW" : "ZOOM: WAITING FOR CAPTURE", 1, 0xFD20, 0x0000)) < 0) return r; }
    { /* trigger marker (INFERENCE I): the capture starts s[0x30] samples before the trigger (acq_ring_start = head - tail), so the trigger sits at column tail/fm */
        uint32_t q, tail = (uint32_t)a->img[0x30] | (uint32_t)a->img[0x31] << 8 | (uint32_t)a->img[0x32] << 16 | (uint32_t)a->img[0x33] << 24, fm = (uint32_t)a->img[0xE4] | (uint32_t)a->img[0xE5] << 8 | (uint32_t)a->img[0xE6] << 16 | (uint32_t)a->img[0xE7] << 24;
        if (!fm_q16(fm, &q) && tail < 0x10000u && a->wf_src == 2) { uint64_t c = ((uint64_t)tail << 16) / q; if (c < PW) { if ((r = gfx_vline(b, PX + (int)c, PY, 6, 0xF81F))) return r; } }
    }
    return 0;
}
static int draw_menu(const struct app *a, const struct lcd_backend *b)
{
    static const char *const nm[CTL_COUNT] = { "RUN/STOP", "TIMEBASE", "CHANNELS", "A RANGE", "A POS", "A CPL", "B RANGE", "B POS", "B CPL", "SINGLE", "SEL CH", "TRG SRC", "TRG MODE", "TRG SLOPE", "LVL MODE", "H POS*", "A PROBE", "B PROBE", "Z PAN*", "CUR SHOW", "CUR SEL", "CUR MOVE", "CUR CH" };
    char m[40], *o; int r; const uint8_t *s = a->img;
    if ((r = lcd_fill_rect(b, PX + 150, PY + 2, 148, 9 * CTL_COUNT + 4, 0x0000))) return r;
    for (unsigned i = 0; i < CTL_COUNT; i++) {
        o = m; o = cat(o, i == a->menu_item ? ">" : " "); o = cat(o, nm[i]); o = cat(o, " ");
        switch (i) {
        case CTL_RUNSTOP: o = cat(o, s[0] == 2 ? "SGL" : s[0] ? "RUN" : "STOP"); break;
        case CTL_TIMEBASE: o = cat(o, "IDX "); o = u32s(o, s[0x14]); break;
        case CTL_CHMODE: o = cat(o, s[2] ? "A+B" : "A"); break;
        case CTL_A_RANGE: o = u32s(o, s[0x4A]); break;
        case CTL_B_RANGE: o = u32s(o, s[0x8C]); break;
        case CTL_A_POS: o = s32s(o, (int32_t)((uint32_t)s[0x50] | (uint32_t)s[0x51] << 8 | (uint32_t)s[0x52] << 16 | (uint32_t)s[0x53] << 24)); break;
        case CTL_B_POS: o = s32s(o, (int32_t)((uint32_t)s[0x94] | (uint32_t)s[0x95] << 8 | (uint32_t)s[0x96] << 16 | (uint32_t)s[0x97] << 24)); break;
        case CTL_A_COUPLING: o = cat(o, s[0x74] == 1 ? "AC" : "DC"); break;
        case CTL_B_COUPLING: o = cat(o, s[0xB4] == 1 ? "AC" : "DC"); break;
        case CTL_SINGLE: o = cat(o, "(KEY 3)"); break;
        case CTL_CHSEL: o = cat(o, s[2] == 1 ? (s[0x12E] ? "CH2" : "CH1") : "CH1"); break;
        case CTL_TRIG_SRC: o = cat(o, s[2] == 1 && s[0x40] ? "CH2" : "CH1"); break;
        case CTL_TRIG_MODE: o = cat(o, s[0x41] ? "normal" : "Auto"); break;
        case CTL_TRIG_SLOPE: o = cat(o, s[0x42] ? "Fall" : "Rise"); break;
        case CTL_LEVEL_MODE: o = cat(o, s[0x43] ? "Manual" : "Auto"); break;
        case CTL_ZPAN: if (!s[0x145]) { o = cat(o, "(no zoom)"); break; } { int64_t h = 0; for (int k = 7; k >= 0; k--) h = (int64_t)((uint64_t)h << 8 | s[0x148 + k]); o = s32s(o, (int32_t)(h / 1000)); o = cat(o, "ns"); } break;
        case CTL_CUR_VIS: o = cat(o, a->cur.vis == CUR_VIS_OFF ? "OFF" : a->cur.vis == CUR_VIS_V ? "V" : a->cur.vis == CUR_VIS_T ? "T" : "V+T"); break;
        case CTL_CUR_SEL: o = cat(o, a->cur.vis ? (a->cur.sel == CUR_V1 ? "V1" : a->cur.sel == CUR_V2 ? "V2" : a->cur.sel == CUR_T1 ? "T1" : "T2") : "-"); break;
        case CTL_CUR_MOVE: if (!a->cur.vis) { o = cat(o, "-"); break; } o = u32s(o, a->cur.sel < 2 ? a->cur.v[a->cur.sel] : a->cur.t[a->cur.sel - 2u]); break;
        case CTL_CUR_CH: o = cat(o, a->cur.ch ? "B" : "A"); break;
        default: { int64_t h = 0; for (int k = 7; k >= 0; k--) h = (int64_t)((uint64_t)h << 8 | s[0x20 + k]); o = s32s(o, (int32_t)(h / 1000)); o = cat(o, "ns"); break; }
        }
        *o = 0;
        if ((r = gfx_text(b, PX + 152, PY + 4 + (int)i * 9, m, 1, i == a->menu_item ? 0xFFE0 : 0xFFFF, 0x0000)) < 0) return r;
    }
    return 0;
}
/* R24: read-only viewer of a STORED record (rows of the stored display record + stored timebase/window); clearly NOT a live capture, no live measurements are shown with it. */
static int draw_rec(const struct app *a, const struct lcd_backend *b)
{
    static const uint16_t col[2] = { 0xFD20, 0xB81F }; char t[56], *o = t; int r; const unsigned first = (unsigned)(a->rv.set[0xE0] | a->rv.set[0xE1] << 8), last = (unsigned)(a->rv.set[0xE2] | a->rv.set[0xE3] << 8);
    if ((r = draw_panel(b, PY, PH, &a->wfa, &a->wfb, 0, 1, 0, col))) return r;
    for (int ch = 0; ch < (a->rv.set[2] ? 2 : 1); ch++)
        for (unsigned x = first; x <= last && x < SR_COLS; x++) {
            int y0 = PY + (int)a->rv.rows[2 * ch + 1][x] * PH / 256, y1 = PY + (int)a->rv.rows[2 * ch][x] * PH / 256;
            if (y1 < y0) y1 = y0;
            if ((r = gfx_vline(b, PX + (int)x, y0, y1 - y0 + 1, col[ch]))) return r;
        }
    o = cat(o, "SAVED RECORD "); o = u32s(o, a->rv_n + 1u); *o++ = '/'; o = u32s(o, a->rix.count); o = cat(o, " SLOT "); o = u32s(o, a->rv_slot); o = cat(o, "  NOT LIVE  TB IDX "); o = u32s(o, a->rv.set[0x14]); *o = 0;
    return gfx_text(b, PX + 4, PY + 2, t, 1, 0xF81F, 0x0000) < 0 ? -1 : 0;
}
int app_view_draw(const struct app *a, const struct lcd_backend *b)
{
    static const char *const ph[] = { "BOOT", "NO CONFIG", "RUN", "FAULT" };
    char m[56], *o = m; int r;
    o = cat(o, ph[a->phase]);
    if (a->phase == APP_RUN && a->use_trig) o = cat(o, !a->fe_ready ? " GATED" : a->img[0] == 2 ? " SGL" : a->img[0] == 1 ? " RUN" : " STOP");
    *o = 0;                                                                                  /* FW-DEV-02 (EMU-02 finding): phase + mode only at scale 2 (<= 9 chars = 108 px) so it can never reach the scale label at x = 150; the F/E counters moved to the status line below */
    if ((r = lcd_fill_rect(b, 0, 0, LCD_W, 22, 0x0000))) return r;
    if ((r = gfx_text(b, 4, 4, m, 2, a->phase == APP_FAULT ? 0xF800 : 0xFFFF, 0x0000)) < 0) return r;
    if (a->cfg_reason == 0 && a->phase != APP_BOOT && a->set.rate_d) { char t[40]; *scale_txt(t, a) = 0; if ((r = gfx_text(b, 150, 4, t, 1, 0x07FF, 0x0000)) < 0) return r; }
    if (a->phase == APP_RUN && a->use_trig) { const uint8_t *s = a->img; char t[48]; o = t; o = cat(o, "SEL "); o = cat(o, s[2] == 1 && s[0x12E] ? "CH2" : "CH1"); o = cat(o, " TRG "); o = cat(o, s[2] == 1 && s[0x40] ? "CH2 " : "CH1 "); o = cat(o, s[0x41] ? "normal " : "Auto "); o = cat(o, s[0x42] ? "Fall " : "Rise "); o = cat(o, s[0x43] ? "Man" : "AutoLvl"); *o = 0; if ((r = gfx_text(b, 150, 13, t, 1, 0xFFFF, 0x0000)) < 0) return r; }
    if (a->img[0x145]) { char t[32], *q = t; q = cat(q, "ZM "); q = u32s(q, a->img[0x14]); q = cat(q, ">"); q = u32s(q, a->img[0x144]); *q = 0; if ((r = gfx_text(b, 262, 4, t, 1, 0xAFE5, 0x0000)) < 0) return r; }   /* R24: zoom active: main -> second-view timebase index (stock s[0x14], s[0x144]); FW-DEV-02: moved to (262,4) and shortened - at (250,14) it overlapped the trigger text (x 150..314, y 13..19) */
    if (a->rv_valid) { if ((r = draw_rec(a, b))) return r; }
    else if ((r = draw_wave(a, b))) return r;
    if (a->img[0x131] & 1) { if ((r = draw_menu(a, b))) return r; }
    if (a->wf_valid && a->wf_epoch != a->set_epoch && (r = gfx_text(b, PX + 4, PY + PH - 12, "RETAINED: OLD SETTINGS", 1, 0xFD20, 0x0000)) < 0) return r;
    if ((r = lcd_fill_rect(b, 0, PY + PH + 4, LCD_W, 50, 0x0000))) return r;
    if (a->pk_req && (r = gfx_text(b, PX + 4, PY + PH - 10, "PWR KEY LONG: SHUTDOWN REQUEST NOT EXECUTED", 1, 0xFFE0, 0x0000)) < 0) return r;
    if (a->img[0xEF] == 2 && (r = gfx_text(b, PX + 4, PY + 4, "LIMIT: TIMEBASE BEYOND SAMPLING", 1, 0xF800, 0x0000)) < 0) return r;
    o = m; o = cat(o, "RAW/NOMINAL, NOT VALIDATED  SRC "); o = cat(o, a->wf_src == 1 ? "ENV" : a->wf_src == 2 ? "BUF" : a->wf_src == 4 ? "NRM" : "-"); *o = 0;
    if ((r = gfx_text(b, 4, PY + PH + 6, m, 1, 0xFFE0, 0x0000)) < 0) return r;
    { char c[40], *q = c; q = cat(q, "F"); q = u32s(q, a->frames); q = cat(q, " E"); q = s32s(q, a->last_err); *q = 0; c[17] = 0;   /* x = 216: right of the 35-character status text (ends x = 214), 104 px = 17 characters, longer values are cut */
      if ((r = gfx_text(b, 216, PY + PH + 6, c, 1, 0xFFFF, 0x0000)) < 0) return r; }
    if (a->cfg_reason == 0 && a->phase != APP_BOOT) {
        int64_t va = (int64_t)(int32_t)((uint32_t)a->img[0x4C] | (uint32_t)a->img[0x4D] << 8 | (uint32_t)a->img[0x4E] << 16 | (uint32_t)a->img[0x4F] << 24);
        int64_t vb = (int64_t)(int32_t)((uint32_t)a->img[0x90] | (uint32_t)a->img[0x91] << 8 | (uint32_t)a->img[0x92] << 16 | (uint32_t)a->img[0x93] << 24);
        o = m; o = cat(o, "A "); o = volt_txt(o, va * pmul(a, 0)); o = ptag(o, a, 0); o = cat(o, "/DIV"); if (a->img[2]) { o = cat(o, "  B "); o = volt_txt(o, vb * pmul(a, 1)); o = ptag(o, a, 1); o = cat(o, "/DIV"); } *o = 0;   /* units micro-volt per division: INFERENCE (I) */
        if ((r = gfx_text(b, 4, PY + PH + 14, m, 1, 0xFFFF, 0x0000)) < 0) return r;
    }
    o = m; o = cat(o, "SET "); o = cat(o, a->nvm_set_state == APP_NVM_FLASH ? "FLASH" : a->nvm_set_state == APP_NVM_DEFAULT_MARKER ? "DEFAULT" : a->nvm_set_state == APP_NVM_READ_ERROR ? "READ ERR" : "BUILTIN");
    o = cat(o, "  CAL "); o = cat(o, a->nvm_cal_state == NVM_CAL_RECORD_UNVERIFIED ? "REC UNVERIFIED" : a->nvm_cal_state == NVM_CAL_READ_ERROR ? "READ ERR" : "STOCK DEFAULT"); *o = 0;
    if ((r = gfx_text(b, 4, PY + PH + 22, m, 1, 0xFD20, 0x0000)) < 0) return r;
    if (a->st.valid) { o = m; o = cat(o, "RAW MIN "); o = s32s(o, a->st.vmin); o = cat(o, " MAX "); o = s32s(o, a->st.vmax); o = cat(o, " SUM "); o = s32s(o, a->st.sum); o = cat(o, " PP "); o = u32s(o, (uint32_t)(a->st.vmax - a->st.vmin));
        if (a->sm[0].tim && a->sm[0].fq.freq > 0 && a->sm_epoch == a->set_epoch) { uint64_t f = (uint64_t)a->sm[0].fq.freq / 1000000u; o = cat(o, " F "); o = u32s(o, (uint32_t)f); o = cat(o, "HZ~ D "); o = u32s(o, a->sm[0].fq.duty_hi / 10u); o = cat(o, "%"); }   /* stock 0x800066C8 form; G14 geometry inferred -> NOMINAL (~) */
        else if (!a->td_err) { o = cat(o, " T "); o = u32s(o, a->td.period_q8 >> 8); o = cat(o, "."); o = u32s(o, ((a->td.period_q8 & 255u) * 10u) >> 8); o = cat(o, "SMP D "); o = u32s(o, a->td.duty_x10 / 10u); o = cat(o, "%"); }
        *o = 0;
        if ((r = lcd_fill_rect(b, 0, PY + PH + 29, LCD_W, 9, 0x0000))) return r;
        if ((r = gfx_text(b, 4, PY + PH + 30, m, 1, 0x07E0, 0x0000)) < 0) return r; }
    if (a->sm[0].valid && a->sm_epoch == a->set_epoch && a->wf_epoch == a->set_epoch) {
        const struct meas_stock_out *v = &a->sm[0].v; const struct meas_stock_tb *t = &a->sm[0].tb; char *q = m;
        q = cat(q, "STK PP "); q = volt_txt(q, (v->pp) * pmul(a, 0)); q = cat(q, " AVG "); q = volt_txt(q, (v->avg < 0 ? -v->avg : v->avg) * pmul(a, 0)); q = cat(q, " RMS "); q = volt_txt(q, (v->rms) * pmul(a, 0));
        if (!a->sm[0].tb_off) { q = cat(q, " TOP "); q = volt_txt(q, (t->top < 0 ? -t->top : t->top) * pmul(a, 0)); q = cat(q, " BAS "); q = volt_txt(q, (t->base < 0 ? -t->base : t->base) * pmul(a, 0)); } else q = cat(q, " TOP/BASE N/A");   /* R24: stock never runs the top/base engine with the reachable masks (7) */
        *q = 0;
        if ((r = lcd_fill_rect(b, 0, PY + PH + 37, LCD_W, 9, 0x0000))) return r;
        if ((r = gfx_text(b, 4, PY + PH + 38, m, 1, 0x07E0, 0x0000)) < 0) return r;
    } else if (a->st.valid && a->st.n && a->wf_epoch == a->set_epoch && a->nom.valid) {
        char *q = m; q = cat(q, "NOM PP "); q = volt_txt(q, (a->nom.pp_uv) * pmul(a, 0)); q = cat(q, " AVG "); q = volt_txt(q, (a->nom.avg_uv < 0 ? -a->nom.avg_uv : a->nom.avg_uv) * pmul(a, 0)); q = cat(q, " RMS "); q = volt_txt(q, (a->nom.rms_uv) * pmul(a, 0)); q = cat(q, " AC "); q = volt_txt(q, a->nom.acrms_uv); *q = 0;
        if ((r = lcd_fill_rect(b, 0, PY + PH + 37, LCD_W, 9, 0x0000))) return r;
        if ((r = gfx_text(b, 4, PY + PH + 38, m, 1, 0x07E0, 0x0000)) < 0) return r;
    }
    { static const char *const gn[8] = { "SINE", "SQUARE", "TRIANGLE", "SAW", "HALFSINE", "ABSSINE", "ROM(UNSUP)", "NOISE" };            /* R17 generator status line (local only; NOT electrically validated) */
      o = m; o = cat(o, "GEN "); o = cat(o, a->gen.fault ? "FAULT " : a->gen.cfg.enable ? "ON " : "OFF "); if (a->gen.out_state == GEN_OUT_UNKNOWN) o = cat(o, "OUT? "); else if (a->gen.out_state == GEN_OUT_UNCONFIRMED) o = cat(o, "(UNCONF) "); o = cat(o, gn[a->gen.cfg.type & 7u]); o = cat(o, " "); o = u32s(o, a->gen.cfg.freq01 / 10u); *o++ = '.'; o = u32s(o, a->gen.cfg.freq01 % 10u); o = cat(o, "HZ D"); o = u32s(o, a->gen.cfg.duty);
      if (a->gen_page) { o = cat(o, " PAGE CUR "); o = u32s(o, a->gen_cursor); } *o = 0;
      if (a->gen_page && (r = gfx_text(b, 4, 224, m, 1, a->gen.fault ? 0xF800 : a->gen.cfg.enable ? 0xFFE0 : 0x7BEF, 0x0000)) < 0) return r; }
    { o = m; o = cat(o, "B"); if (a->pw.valid) { o = u32s(o, a->pw.bar); o = cat(o, "/16"); if (a->pw.low) o = cat(o, "!"); } else o = cat(o, "--"); o = cat(o, " G:"); o = cat(o, a->gen.fault ? "FLT" : a->gen.cfg.enable ? "ON" : "OFF"); *o = 0;   /* R18: battery model + generator state; shutdown is not wired */
      if ((r = lcd_fill_rect(b, 190, 233, 130, 7, 0x0000)) || (r = gfx_text(b, 190, 233, m, 1, a->pw.low || a->gen.fault ? 0xF800 : a->gen.cfg.enable ? 0xFFE0 : 0x7BEF, 0x0000)) < 0) return r; }
    if (a->phase == APP_NO_CONFIG) { o = m; o = cat(o, "NO ACQ CONFIG, REASON "); o = s32s(o, a->cfg_reason); *o = 0; if ((r = gfx_text(b, PX + 8, PY + 24, m, 1, 0xFD20, 0x0000)) < 0) return r; }
    return gfx_text(b, 4, 233, a->link_ok ? "FPGA LINK OK  NOT HW VALIDATED" : "FPGA LINK FAIL", 1, a->link_ok ? 0x07E0 : 0xF800, 0x0000) < 0 ? -1 : 0;
}
