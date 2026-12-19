/* V10 standalone diagnostic application (NOT physically validated). Entered by stock boot0 (DRAM/clocks already configured by boot0, V; see docs/BOOT_PATHS.md).
 * Brings up: timer1 -> LCD -> backlight PWM1 (PF5, probable; role from call order only) -> UART2 (PD13/PD14, 115200 using the stock divisor formula)
 * and then shows a status page and the raw front-panel row inputs PD11/PD12 (read-only; the shift-register chain is NOT driven because the upper control
 * bits are not understood). No FPGA access, no power-latch (PE6) writes, no shutdown. Failures are reported on UART2 and on the LCD where possible,
 * then the firmware parks (nothing continues after a failed step). */
#include "f1c100s_timer.h"
#include "f1c100s_pio.h"
#include "f1c100s_pwm.h"
#include "f1c100s_uart.h"
#include "gfx.h"
#include "lcd_ctrl.h"
#define FW_ID "DSO2512G V10 STANDALONE R5 EXPERIMENTAL"
#define BOARD_ID "PCB V10.1.1-III"
#define STOCK_CPU_HZ 408000000u      /* argument of stock uart_init at 0x800154F4; INFERRED clock, not measured */
#define POLL 2000000u
extern const struct lcd_backend v10_lcd_backend;
int v10_lcd_start(void);
static int g_uart_ok;
static void say(const char *s) { if (g_uart_ok) (void)f1c_uart_puts(2, s, POLL); }
static void line(int row, const char *s, uint16_t c) { (void)gfx_text(&v10_lcd_backend, 8, 8 + row * 20, s, 2, c, 0x0000); say(s); say("\r\n"); }
static int fail(const char *what, int code, int lcd_ok)
{
    char m[40]; unsigned n = 0;
    for (const char *p = what; *p && n < 28; p++) m[n++] = *p;
    m[n++] = ' '; m[n++] = 'E'; m[n++] = '='; m[n++] = (char)('0' + (code < 0 ? -code : code) % 10); m[n] = 0;
    say("FAIL "); say(m); say("\r\n");
    if (lcd_ok) (void)gfx_text(&v10_lcd_backend, 8, 200, m, 2, 0xF800, 0x0000);
    return 1;
}
static const char hexd[] = "0123456789ABCDEF";
int main(void)
{
    if (f1c_timer1_init()) return 1;                                               /* no output path yet: park via start.S */
    /* UART2 first so that later failures can be reported; pin mux as stock 0x800034C4: PD mask 0x6000, function 3, pull 2 */
    f1c_pio_config(F1C_PORT_D, 0x6000u, 3, F1C_PULL_DOWN);
    g_uart_ok = (f1c_uart_init(2, STOCK_CPU_HZ, 115200) == 0);
    say("\r\n" FW_ID "\r\n");
    int r = v10_lcd_start();
    if (r) return fail("LCD", r, 0);
    (void)lcd_fill_rect(&v10_lcd_backend, 0, 0, LCD_W, LCD_H, 0x0000);
    r = f1c_pwm1_init(10000u, POLL);                                               /* PF5 = PWM1, alt 4 (stock 0x8001AC40: mask 0x20, function 4) */
    if (r) return fail("PWM", r, 1);
    f1c_pio_config(F1C_PORT_F, 0x20u, 4, F1C_PULL_NONE);
    r = f1c_pwm1_set_percent(10000u, 50u, POLL);                                  /* stock duty 0x32 = 50 at 0x8001553C */
    if (r) return fail("PWM", r, 1);
    line(0, "DSO2512G V10", 0xFFFF);
    line(1, "STANDALONE R5", 0xFFE0);
    line(2, BOARD_ID, 0x07FF);
    line(3, g_uart_ok ? "UART2 115200 OK" : "UART2 FAILED", g_uart_ok ? 0x07E0 : 0xF800);
    line(4, "FPGA: NOT STARTED", 0xFFFF);
    line(5, "NOT VALIDATED", 0xF800);
    f1c_pio_config(F1C_PORT_D, 0x1800u, F1C_MODE_IN, F1C_PULL_DOWN);              /* PD11/PD12 inputs as stock 0x80012520; outputs untouched */
    unsigned last = 0xFFu;
    for (;;) {
        unsigned d = (f1c_pio_read(F1C_PORT_D) >> 11) & 3u;
        if (d != last) {
            static char m[] = "ROWS PD11/12 = 0"; m[15] = hexd[d];
            (void)gfx_text(&v10_lcd_backend, 8, 8 + 7 * 20, m, 2, 0xFFFF, 0x0000);
            say(m); say("\r\n");
            last = d;
        }
    }
}
