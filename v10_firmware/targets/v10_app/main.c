/* V10 standalone application target (R9). Same bring-up as lcd_bringup (timer1, UART2, LCD, PWM1 backlight) plus FPGA SPI1 init, the stock-established
 * link self-test and the acquisition lifecycle (app.c). NOT physically validated. No flash/EXE header is produced. Not run on hardware. */
#include "f1c100s_timer.h"
#include "f1c100s_pio.h"
#include "f1c100s_pwm.h"
#include "f1c100s_uart.h"
#include "gfx.h"
#include "lcd_ctrl.h"
#include "app.h"
#include "nor_ro.h"
#include "app_usb.h"
#define STOCK_CPU_HZ 408000000u
#define POLL 2000000u
extern const struct lcd_backend v10_lcd_backend;
extern const struct fpga_ops v10_fpga_ops;
int v10_lcd_start(void);
int v10_fpga_init(void);
unsigned v10_panel_direct(void);
int app_view_draw(const struct app *a, const struct lcd_backend *b);
static struct app g_app;
static struct app_usb g_usb;
/* R12 board hooks: PD data port of the shift chain (PD17 data, PD18 latch, PD19 clock) and the 3 MHz down counter of timer 1 */
static uint32_t pd_rd(void *c) { (void)c; return f1c_pio_read(F1C_PORT_D); }
static void pd_wr(void *c, uint32_t v) { (void)c; f1c_pio_write(F1C_PORT_D, v); }
static void pd_cfg(void *c, unsigned port, uint32_t mask, unsigned mode, unsigned pull) { (void)c; f1c_pio_config(port, mask, mode, pull); }
static const struct fe_pd g_pd = { pd_rd, pd_wr, 0, pd_cfg };
static uint32_t now_fn(void) { return f1c_timer1_cur(); }
static uint32_t pe_rd(void *c) { (void)c; return f1c_pio_read(F1C_PORT_E); }
static void kdelay(void *c, uint32_t us) { (void)c; (void)f1c_delay_us(us); }
static void kbeep(void *c, uint32_t d) { (void)c; (void)d; }                  /* stock beeper 0x80005F00 not reconstructed: no sound */
static const struct kp_hw g_khw = { pe_rd, kdelay, kbeep, 0 };
static uint8_t bat_rd(void) { return (uint8_t)(f1c_rd32(0x01C2340Cu) & 0x3Fu); }   /* LRADC data0, read-only (stock 0x80014BAC) */
static int g_uart_ok;
static void say(const char *s) { if (g_uart_ok) (void)f1c_uart_puts(2, s, POLL); }
int main(void)
{
    if (f1c_timer1_init()) return 1;
    f1c_pio_config(F1C_PORT_D, 0x6000u, 3, F1C_PULL_DOWN);
    g_uart_ok = (f1c_uart_init(2, STOCK_CPU_HZ, 115200) == 0);
    say("\r\nDSO2512G V10 APP R14 EXPERIMENTAL\r\n");
    if (v10_lcd_start()) { say("FAIL LCD\r\n"); return 2; }
    (void)lcd_fill_rect(&v10_lcd_backend, 0, 0, LCD_W, LCD_H, 0x0000);
    if (f1c_pwm1_init(10000u, POLL)) { say("FAIL PWM\r\n"); return 3; }
    f1c_pio_config(F1C_PORT_F, 0x20u, 4, F1C_PULL_NONE);
    if (f1c_pwm1_set_percent(10000u, 50u, POLL)) { say("FAIL PWM\r\n"); return 3; }
    int r = v10_fpga_init();
    if (!r) r = app_init(&g_app, &v10_fpga_ops);
    if (!r) { int nr = nor_ro_init(); if (nr) say("FAIL NOR INIT\r\n"); if (!app_load_persistent(&g_app, nr ? 0 : nor_ro_read, ACQ_TB_REG7_DEFAULT_CLOCK)) { (void)app_set_hw(&g_app, &g_pd, now_fn); app_set_keys(&g_app, &g_khw); } else say("PERSIST GATED\r\n"); }      /* R13: READ-ONLY flash (settings 0x2B0000, calibration 0x2B1000); never written; failure -> gated */
    else { g_app.phase = APP_FAULT; g_app.last_err = r; }
    say(r ? "FPGA FAIL\r\n" : "FPGA LINK OK\r\n");
    f1c_pio_config(F1C_PORT_D, 0x1800u, F1C_MODE_IN, F1C_PULL_DOWN);              /* PD11/PD12 inputs only, as stock 0x80012520 */
    if (app_usb_init(&g_usb, &g_app, now_fn)) say("USB INACTIVE\r\n"); else say("USB CDC READY (UNVALIDATED)\r\n");      /* R16: failure leaves the instrument running */
    g_app.bat_read = bat_rd;                                                      /* R18: sampling only; LRADC init (stock 0x80014BC0) and the PE6 latch are NOT executed by this application */
    unsigned last = 0xFFu; uint32_t shown = 0xFFFFFFFFu;
    for (;;) {
        (void)app_step(&g_app);                                                   /* bounded; no-op without configuration */
        unsigned d = v10_panel_direct();                                          /* read-only row sample; key meaning is U */
        if (d != last) { last = d; say(d ? "ROW ACTIVE\r\n" : "ROWS IDLE\r\n"); }
        if (g_app.frames + g_app.wf_frames + g_app.key_events + g_app.set_epoch != shown || g_app.phase != APP_RUN) { if (g_app.frames + g_app.wf_frames + g_app.key_events + g_app.set_epoch != shown || shown == 0xFFFFFFFFu) { shown = g_app.frames + g_app.wf_frames + g_app.key_events + g_app.set_epoch; (void)app_view_draw(&g_app, &v10_lcd_backend); } }
        { uint32_t t0 = now_fn(); do { app_usb_service(&g_usb); } while ((uint32_t)(t0 - now_fn()) < 60000u); }      /* R16: 20 ms pacing replaced by a USB-servicing wait (3 MHz down counter); each service call is bounded */
    }
}
