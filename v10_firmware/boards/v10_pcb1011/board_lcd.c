/* V10 LCD GPIO backend. Waveforms replicate the stock routines bit for bit:
 *  cmd   0x80015220: PD_DAT = (PD_DAT & ~0x7FF) | c ; |= WR ; |= RS|CS            (WR rising edge latches, CS ends high)
 *  data  0x80015250: PD_DAT = (PD_DAT & ~0x5FF) | d | RS ; |= WR ; |= CS
 *  pixel stream: begin 0x800152D0 clears CS and saves PD_DAT; per pixel hi byte, WR high, lo byte, WR high (0x80015284); end 0x80015300 sets CS. */
#include "board_pins.h"
#include "lcd_ctrl.h"
#include "f1c100s_timer.h"
#define PD F1C_PORT_D
static void cmd(uint8_t c)
{
    uint32_t v = (f1c_pio_read(PD) & ~0x7FFu) | c;
    f1c_pio_write(PD, v);
    v |= V10_LCD_WR; f1c_pio_write(PD, v);
    v |= V10_LCD_RS | V10_LCD_CS; f1c_pio_write(PD, v);
}
static void data(uint8_t d)
{
    uint32_t v = (f1c_pio_read(PD) & ~(V10_LCD_WR | V10_LCD_CS | 0xFFu)) | d | V10_LCD_RS;
    f1c_pio_write(PD, v);
    v |= V10_LCD_WR; f1c_pio_write(PD, v);
    v |= V10_LCD_CS; f1c_pio_write(PD, v);
}
static uint32_t img;               /* stock keeps this copy at 0x8009E1E0 */
static void pix_begin(void) { f1c_pio_clear(PD, V10_LCD_CS); img = f1c_pio_read(PD); }
static void pix(uint16_t p)
{
    uint32_t v = ((img >> 9) << 9) | (p >> 8);
    f1c_pio_write(PD, v);
    v |= V10_LCD_WR; f1c_pio_write(PD, v);
    v = ((v >> 9) << 9) | (p & 0xFFu);
    f1c_pio_write(PD, v);
    v |= V10_LCD_WR; f1c_pio_write(PD, v);
    img = v;   /* stock re-reads its saved image each pixel; the high bits never change, so the result is identical */
}
static void pix_end(void) { f1c_pio_set(PD, V10_LCD_CS); }
const struct lcd_backend v10_lcd_backend = { cmd, data, pix_begin, pix, pix_end, f1c_delay_ms };
/* 0x8000198C: GPIO set-up, then the controller init (tail call 0x80014EEC). The stock reaches this after the timer is running. */
int v10_lcd_gpio_init(void)
{
    f1c_pio_config(PD, V10_LCD_GPIO_MASK, F1C_MODE_OUT, F1C_PULL_NONE);
    int rc = f1c_delay_ms(100);
    if (rc) return rc;
    f1c_pio_set(PD, V10_LCD_CS); f1c_pio_set(PD, V10_LCD_WR); f1c_pio_set(PD, V10_LCD_RS);
    return f1c_delay_ms(10);
}
int v10_lcd_start(void) { int rc = v10_lcd_gpio_init(); return rc ? rc : lcd_init(&v10_lcd_backend); }
