/* Display for the V10 application: status lines and a raw-code trace of the last valid CH-A capture (8-bit code 0..255 mapped to the plot height;
 * NO voltage scale, NO time scale: calibration and timebase are U). Text and lines use the shared gfx layer. */
#include "app.h"
#include "gfx.h"
#define PX 10
#define PY 40
#define PW 300
#define PH 150
static char *u32s(char *o, uint32_t v) { char t[11]; int n = 0; do { t[n++] = (char)('0' + v % 10u); v /= 10u; } while (v); while (n) *o++ = t[--n]; return o; }
static char *s32s(char *o, int32_t v) { if (v < 0) { *o++ = '-'; return u32s(o, (uint32_t)0 - (uint32_t)v); } return u32s(o, (uint32_t)v); }
static char *cat(char *o, const char *s) { while (*s) *o++ = *s++; return o; }
int app_view_draw(const struct app *a, const struct lcd_backend *b)
{
    static const char *const ph[] = { "BOOT", "NO CONFIG", "RUN", "FAULT" };
    char m[48], *o = m; int r;
    o = cat(o, ph[a->phase]); o = cat(o, " F"); o = u32s(o, a->frames); o = cat(o, " E"); o = s32s(o, a->last_err); *o = 0;
    if ((r = lcd_fill_rect(b, 0, 0, LCD_W, 22, 0x0000))) return r;
    if ((r = gfx_text(b, 4, 4, m, 2, a->phase == APP_FAULT ? 0xF800 : 0xFFFF, 0x0000)) < 0) return r;
    if ((r = lcd_fill_rect(b, PX, PY, PW, PH, 0x0000))) return r;
    if ((r = gfx_rect(b, PX - 1, PY - 1, PW + 2, PH + 2, 0x7BEF))) return r;
    if (a->st.valid) {
        uint32_t n; const uint8_t *d = acq_session_samples(&a->ses, 0, &n); int px = 0, py = 0;
        if (!d) return 0;
        for (int x = 0; x < PW; x++) {
            uint32_t i = ((uint32_t)x * n) / PW;
            int y = PY + PH - 1 - (int)((uint32_t)d[i] * (PH - 1) / 255u);
            if (x && (r = gfx_line(b, PX + px, py, PX + x, y, 0x07E0))) return r;
            px = x; py = y;
        }
        o = m; o = cat(o, "RAW MIN "); o = s32s(o, a->st.vmin); o = cat(o, " MAX "); o = s32s(o, a->st.vmax); *o = 0;
        if ((r = lcd_fill_rect(b, 0, PY + PH + 6, LCD_W, 18, 0x0000))) return r;
        if ((r = gfx_text(b, 4, PY + PH + 8, m, 2, 0xFFE0, 0x0000)) < 0) return r;
        o = m; o = cat(o, "RAW MEAN*N "); o = s32s(o, a->st.sum); o = cat(o, " N "); o = u32s(o, a->st.n); *o = 0;
        if ((r = lcd_fill_rect(b, 0, PY + PH + 28, LCD_W, 18, 0x0000))) return r;
        if ((r = gfx_text(b, 4, PY + PH + 30, m, 2, 0xFFE0, 0x0000)) < 0) return r;
    } else if (a->phase == APP_NO_CONFIG) {
        if ((r = gfx_text(b, PX + 8, PY + 8, "NO ACQ CONFIG SOURCE", 2, 0xFD20, 0x0000)) < 0) return r;
        if ((r = gfx_text(b, PX + 8, PY + 30, "TIMEBASE 0x8000FA28", 2, 0xFD20, 0x0000)) < 0) return r;
        if ((r = gfx_text(b, PX + 8, PY + 52, "NOT RECONSTRUCTED", 2, 0xFD20, 0x0000)) < 0) return r;
    }
    return gfx_text(b, 4, 224, a->link_ok ? "FPGA LINK OK  NOT VALIDATED" : "FPGA LINK FAIL", 1, a->link_ok ? 0x07E0 : 0xF800, 0x0000) < 0 ? -1 : 0;
}
