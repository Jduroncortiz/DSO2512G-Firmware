#include "lcd_ctrl.h"
int lcd_init(const struct lcd_backend *b)
{
    for (unsigned i = 0; i < lcd_init_seq_len; i++) {
        const struct lcd_ev *e = &lcd_init_seq[i];
        if (e->kind == 0) b->cmd(e->val);
        else if (e->kind == 1) b->data(e->val);
        else { int rc = b->delay_ms(e->val); if (rc) return rc; }
    }
    return 0;
}
static void pair(const struct lcd_backend *b, unsigned v) { b->data((uint8_t)(v >> 8)); b->data((uint8_t)v); }
int lcd_window(const struct lcd_backend *b, unsigned x, unsigned y, unsigned w, unsigned h)
{
    if (x >= LCD_W || y >= LCD_H || !w || !h || w > LCD_W - x || h > LCD_H - y) return -1;
    b->cmd(0x2A); pair(b, x); pair(b, x + w - 1u);
    b->cmd(0x2B); pair(b, y); pair(b, y + h - 1u);
    return 0;
}
int lcd_fill_rect(const struct lcd_backend *b, unsigned x, unsigned y, unsigned w, unsigned h, uint16_t c)
{
    if (lcd_window(b, x, y, w, h)) return -1;
    b->cmd(0x2C);                                   /* memory write: stock sends 0x2C after the window (S: stock framebuffer transfer 0x8001165C = window, cmd 0x2C, begin 0x800152D0, 76800 pixels via 0x80015284) */
    b->pixels_begin();
    for (unsigned i = 0; i < w * h; i++) b->pixel(c);
    b->pixels_end();
    return 0;
}
