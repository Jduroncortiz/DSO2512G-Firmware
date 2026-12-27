#include "gfx.h"
static const uint8_t F[][5] = {
 /*' '*/{0,0,0,0,0}, /*!*/{0,0,0x5F,0,0}, /*(*/{0,0x1C,0x22,0x41,0}, /*)*/{0,0x41,0x22,0x1C,0}, /*+*/{8,8,0x3E,8,8}, /*,*/{0,0x50,0x30,0,0},
 /*-*/{8,8,8,8,8}, /*.*/{0,0x60,0x60,0,0}, /*/*/{0x20,0x10,8,4,2},
 /*0*/{0x3E,0x51,0x49,0x45,0x3E}, /*1*/{0,0x42,0x7F,0x40,0}, /*2*/{0x42,0x61,0x51,0x49,0x46}, /*3*/{0x21,0x41,0x45,0x4B,0x31}, /*4*/{0x18,0x14,0x12,0x7F,0x10},
 /*5*/{0x27,0x45,0x45,0x45,0x39}, /*6*/{0x3C,0x4A,0x49,0x49,0x30}, /*7*/{1,0x71,9,5,3}, /*8*/{0x36,0x49,0x49,0x49,0x36}, /*9*/{6,0x49,0x49,0x29,0x1E},
 /*:*/{0,0x36,0x36,0,0}, /*=*/{0x14,0x14,0x14,0x14,0x14}, /*?*/{2,1,0x51,9,6},
 /*A*/{0x7E,0x11,0x11,0x11,0x7E}, /*B*/{0x7F,0x49,0x49,0x49,0x36}, /*C*/{0x3E,0x41,0x41,0x41,0x22}, /*D*/{0x7F,0x41,0x41,0x22,0x1C}, /*E*/{0x7F,0x49,0x49,0x49,0x41},
 /*F*/{0x7F,9,9,9,1}, /*G*/{0x3E,0x41,0x49,0x49,0x7A}, /*H*/{0x7F,8,8,8,0x7F}, /*I*/{0,0x41,0x7F,0x41,0}, /*J*/{0x20,0x40,0x41,0x3F,1},
 /*K*/{0x7F,8,0x14,0x22,0x41}, /*L*/{0x7F,0x40,0x40,0x40,0x40}, /*M*/{0x7F,2,0x0C,2,0x7F}, /*N*/{0x7F,4,8,0x10,0x7F}, /*O*/{0x3E,0x41,0x41,0x41,0x3E},
 /*P*/{0x7F,9,9,9,6}, /*Q*/{0x3E,0x41,0x51,0x21,0x5E}, /*R*/{0x7F,9,0x19,0x29,0x46}, /*S*/{0x46,0x49,0x49,0x49,0x31}, /*T*/{1,1,0x7F,1,1},
 /*U*/{0x3F,0x40,0x40,0x40,0x3F}, /*V*/{0x1F,0x20,0x40,0x20,0x1F}, /*W*/{0x3F,0x40,0x38,0x40,0x3F}, /*X*/{0x63,0x14,8,0x14,0x63}, /*Y*/{7,8,0x70,8,7},
 /*Z*/{0x61,0x51,0x49,0x45,0x43}, /*_*/{0x40,0x40,0x40,0x40,0x40},
 /***/{0x14,0x08,0x3E,0x08,0x14}, /*>*/{0x41,0x22,0x14,0x08,0}, /*[*/{0,0x7F,0x41,0x41,0}, /*]*/{0,0x41,0x41,0x7F,0}, /*~*/{0x08,0x04,0x08,0x10,0x08}, /*%*/{0x23,0x13,0x08,0x64,0x62}
};
const uint8_t *gfx_glyph(char ch)
{
    static const char order[] = " !()+,-./0123456789:=?ABCDEFGHIJKLMNOPQRSTUVWXYZ_*>[]~%";   /* DEFECT-05: *, >, [, ], ~, % appended; existing indices unchanged */
    if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 32);
    for (unsigned i = 0; order[i]; i++) if (order[i] == ch) return F[i];
    return ch == '?' ? F[21] : gfx_glyph('?');
}
int gfx_pixel(const struct lcd_backend *b, int x, int y, uint16_t c)
{
    if (x < 0 || y < 0 || x >= (int)LCD_W || y >= (int)LCD_H) return 0;
    return lcd_fill_rect(b, (unsigned)x, (unsigned)y, 1, 1, c);
}
int gfx_hline(const struct lcd_backend *b, int x, int y, int w, uint16_t c)
{
    if (y < 0 || y >= (int)LCD_H || w <= 0) return 0;
    if (x < 0) { w += x; x = 0; }
    if (x >= (int)LCD_W) return 0;
    if (x + w > (int)LCD_W) w = (int)LCD_W - x;
    return w > 0 ? lcd_fill_rect(b, (unsigned)x, (unsigned)y, (unsigned)w, 1, c) : 0;
}
int gfx_vline(const struct lcd_backend *b, int x, int y, int h, uint16_t c)
{
    if (x < 0 || x >= (int)LCD_W || h <= 0) return 0;
    if (y < 0) { h += y; y = 0; }
    if (y >= (int)LCD_H) return 0;
    if (y + h > (int)LCD_H) h = (int)LCD_H - y;
    return h > 0 ? lcd_fill_rect(b, (unsigned)x, (unsigned)y, 1, (unsigned)h, c) : 0;
}
int gfx_line(const struct lcd_backend *b, int x0, int y0, int x1, int y1, uint16_t c)
{
    int dx = x1 > x0 ? x1 - x0 : x0 - x1, sx = x0 < x1 ? 1 : -1;
    int dy = y1 > y0 ? y0 - y1 : y1 - y0, sy = y0 < y1 ? 1 : -1;   /* dy <= 0 */
    int err = dx + dy;
    for (;;) {
        int r = gfx_pixel(b, x0, y0, c); if (r) return r;
        if (x0 == x1 && y0 == y1) return 0;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}
int gfx_rect(const struct lcd_backend *b, int x, int y, int w, int h, uint16_t c)
{
    if (w <= 0 || h <= 0) return 0;
    int r = gfx_hline(b, x, y, w, c); if (r) return r;
    if ((r = gfx_hline(b, x, y + h - 1, w, c))) return r;
    if ((r = gfx_vline(b, x, y, h, c))) return r;
    return gfx_vline(b, x + w - 1, y, h, c);
}
int gfx_char(const struct lcd_backend *b, int x, int y, char ch, unsigned s, uint16_t fg, uint16_t bg)
{
    if (!s || s > 8) return -1;
    const uint8_t *g = gfx_glyph(ch);
    int w = GFX_ADV(s), h = 7 * (int)s;
    if (x < 0 || y < 0 || x + w > (int)LCD_W || y + h > (int)LCD_H) return 0;      /* glyphs are not partially drawn */
    int r = lcd_window(b, (unsigned)x, (unsigned)y, (unsigned)w, (unsigned)h); if (r) return r;
    b->cmd(0x2C);                                              /* memory write, as lcd_fill_rect */
    b->pixels_begin();
    for (int row = 0; row < h; row++)
        for (int col = 0; col < w; col++) {
            int gc = col / (int)s;
            int on = gc < 5 && ((g[gc] >> (row / (int)s)) & 1);
            b->pixel(on ? fg : bg);
        }
    b->pixels_end();
    return 0;
}
int gfx_text(const struct lcd_backend *b, int x, int y, const char *str, unsigned s, uint16_t fg, uint16_t bg)
{
    for (; *str; str++) { int r = gfx_char(b, x, y, *str, s, fg, bg); if (r) return r; x += GFX_ADV(s); }
    return x;
}
