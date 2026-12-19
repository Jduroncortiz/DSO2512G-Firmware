/* Minimal graphics on top of the shared LCD controller layer: text (5x7 font, scale >=1), pixel, line, rectangle. All coordinates are
 * clipped; functions return 0 on success or a negative value if the backend reports an error. Own implementation (font table written
 * for this project, classic 5x7 column format). */
#ifndef GFX_H
#define GFX_H
#include "lcd_ctrl.h"
int gfx_pixel(const struct lcd_backend *b, int x, int y, uint16_t c);
int gfx_hline(const struct lcd_backend *b, int x, int y, int w, uint16_t c);
int gfx_vline(const struct lcd_backend *b, int x, int y, int h, uint16_t c);
int gfx_line(const struct lcd_backend *b, int x0, int y0, int x1, int y1, uint16_t c);
int gfx_rect(const struct lcd_backend *b, int x, int y, int w, int h, uint16_t c);          /* outline */
int gfx_char(const struct lcd_backend *b, int x, int y, char ch, unsigned scale, uint16_t fg, uint16_t bg);
int gfx_text(const struct lcd_backend *b, int x, int y, const char *s, unsigned scale, uint16_t fg, uint16_t bg);   /* returns x after last glyph or <0 */
const uint8_t *gfx_glyph(char ch);                                     /* 5 column bytes, bit0 = top row; unknown chars map to '?' */
#define GFX_ADV(scale) (6 * (int)(scale))
#endif
