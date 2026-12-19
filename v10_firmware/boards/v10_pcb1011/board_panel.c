/* V10 front panel: 24-bit serial output chain (PD17 data, PD19 clock, PD18 latch) and 16 matrix keys read on PD11/PD12.
 * Logic mirrors stock 0x80012934 (shift), 0x80012698 (scan) and 0x8000979C (direct read). Electrical meaning of the shifted bits is U. */
#include "board_pins.h"
#include "f1c100s_timer.h"
#define PD F1C_PORT_D
/* Initial word verified by decompressing stock RW data at 0x8009E2E0.
 * Other stock routines modify upper bits; do not enable this driver in the
 * standalone target before their electrical functions are understood. */
static uint32_t shadow;
void v10_panel_init(void)                 /* 0x80012520 */
{
    f1c_pio_config(PD, V10_PANEL_OUT_MASK, F1C_MODE_OUT, F1C_PULL_DOWN);
    f1c_pio_config(PD, V10_PANEL_IN_MASK, F1C_MODE_IN, F1C_PULL_DOWN);
    f1c_pio_config(F1C_PORT_E, V10_PANEL_PE11, F1C_MODE_IN, F1C_PULL_DOWN);
    f1c_pio_clear(PD, V10_PANEL_OUT_MASK);
    shadow = 0;
}
void v10_panel_shift24(uint32_t w)        /* low byte first, MSB first inside each byte; then latch pulse */
{
    uint32_t base = f1c_pio_read(PD) & ~V10_PANEL_OUT_MASK;
    for (unsigned byte = 0; byte < 3; byte++, w >>= 8)
        for (unsigned bit = 0; bit < 8; bit++) {
            if (w & (0x80u >> bit)) { f1c_pio_write(PD, base | V10_PANEL_DATA); f1c_pio_write(PD, base | V10_PANEL_DATA | V10_PANEL_CLK); }
            else                    { f1c_pio_write(PD, base);                  f1c_pio_write(PD, base | V10_PANEL_CLK); }
        }
    f1c_pio_write(PD, base | V10_PANEL_LATCH); f1c_pio_write(PD, base);
}
unsigned v10_panel_direct(void)           /* 0x8000979C: 1 = PD11 high, 2 = PD12 high, else 0 */
{
    uint32_t d = f1c_pio_read(PD);
    if (d & 0x800u) return 1;
    return (d & 0x1000u) ? 2u : 0u;
}
int v10_panel_scan(void)   /* returns key code 0 (none) or 2..17, as stock 0x80012698: row*8 - 8 + (column+2) */
{
    if (!v10_panel_direct()) return 0; /* stock 0x80012698 precheck */
    for (unsigned col = 2, sel = 1; col <= 9; col++, sel <<= 1) {
        shadow = (shadow | 0xFFu) & ~sel;
        v10_panel_shift24(shadow);
        if (f1c_delay_us(10)) {
            shadow &= ~0xFFu; v10_panel_shift24(shadow);
            return F1C_TIMER_TIMEOUT;
        }
        uint32_t d = f1c_pio_read(PD); unsigned row = (d & 0x800u) ? 1u : ((d & 0x1000u) ? 2u : 0u);
        if (row) { shadow &= ~0xFFu; v10_panel_shift24(shadow | 0u); return (row << 3) - 8u + col; }
    }
    shadow &= ~0xFFu; v10_panel_shift24(shadow); /* stock no-hit cleanup 0x80012734 onward */
    return 0;
}
