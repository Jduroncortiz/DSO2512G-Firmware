/* Shared 8-bit parallel LCD controller layer (command/data protocol). Board-independent; the GPIO waveform lives in a board backend.
 * Init sequence: V10 routine 0x80014EEC decoded from ARM instructions (tools/extract_lcd_init.py); independently matches skysurf's V9.x
 * lcd_model.c (DSO_V914_offline_R02, 81 events). Window = DCS 0x2A/0x2B with 16-bit big-endian bounds (stock 0x80015194). */
#ifndef LCD_CTRL_H
#define LCD_CTRL_H
#include <stdint.h>
#define LCD_W 320u
#define LCD_H 240u
struct lcd_backend {
    void (*cmd)(uint8_t c);
    void (*data)(uint8_t d);
    void (*pixels_begin)(void);
    void (*pixel)(uint16_t rgb565);
    void (*pixels_end)(void);
    int (*delay_ms)(uint32_t ms); /* zero on success, otherwise abort initialization */
};
struct lcd_ev { uint8_t kind; uint8_t val; };   /* 0 = command, 1 = data, 2 = delay (ms) */
extern const struct lcd_ev lcd_init_seq[];
extern const unsigned lcd_init_seq_len;
int  lcd_init(const struct lcd_backend *b);                      /* replays lcd_init_seq (controller init only; board GPIO is the board's job) */
int  lcd_window(const struct lcd_backend *b, unsigned x, unsigned y, unsigned w, unsigned h);   /* -1 if outside 320x240 */
int  lcd_fill_rect(const struct lcd_backend *b, unsigned x, unsigned y, unsigned w, unsigned h, uint16_t rgb565);
#endif
