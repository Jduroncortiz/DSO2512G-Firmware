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
#include "platform.h"
#include "lifecycle.h"
#include "usb_musb.h"
#include "gen.h"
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
static uint8_t bat_rd(void) { return (uint8_t)(f1c_rd32(PLAT_LRADC_DATA0) & 0x3Fu); }   /* LRADC data0, read-only (stock 0x80014BAC); only wired after plat_lradc_init */
/* R19 lifecycle hooks. Shutdown is executed only with -DV10_SHUTDOWN_ENABLE (default OFF: no physical shutdown is authorised); otherwise a request is only recorded. */
extern uint32_t __ttb[];
static struct life g_life; static volatile uint8_t g_halt, g_wd_stop;
#ifdef V10_SHUTDOWN_ENABLE
static int lh_gen(void *c) { (void)c; if (!g_app.gen.cfg.enable) return 0; return g_app.phase == APP_RUN && g_app.ses.ops ? gen_disable(g_app.ses.ops, &g_app.ses.sh, &g_app.gen) : -1; }
static int lh_acq(void *c) { (void)c; g_halt = 1; return 0; }
static int lh_usb(void *c) { (void)c; usb_musb_disconnect(&g_usb.mu); g_usb.active = 0; return 0; }
static int lh_lcd(void *c) { (void)c; (void)lcd_fill_rect(&v10_lcd_backend, 0, 0, LCD_W, LCD_H, 0x0000); return f1c_pwm1_set_percent(10000u, 0u, POLL); }
static int lh_wd(void *c) { (void)c; g_wd_stop = 1; return 0; }
static int lh_latch(void *c) { (void)c; plat_latch_release(); return 0; }   /* stock clears PE6 (0x80010EB0 / 0x8001D6F4(0)); its role is U */
static const struct life_hooks g_lh = { { lh_gen, lh_acq, lh_usb, lh_lcd, lh_wd, lh_latch }, 0 };
#endif
static int g_uart_ok;
static void say(const char *s) { if (g_uart_ok) (void)f1c_uart_puts(2, s, POLL); }
/* R25 milestones. Each is reported on UART2 as one short bounded line "MS <name>" once UART2 is up (earlier ones are listed together at that moment); the sticky mask is also shown on the LCD
 * until the first capture and in #STATUS BOOT=. No GPIO other than the established pins is used; nothing waits for a reader. */
static uint32_t g_ms;
static const char *const k_msn[] = { "ENTRY", "CLOCK", "MMU", "MEM", "LCD", "FPGA_XPORT", "FPGA_LINK", "FE_READY", "ACQ_READY", "USB", "LOOP", "FAULT", "USB_FAIL", "NOR_FAIL" };
static void sayhex(uint32_t v) { char b[11]; static const char h[] = "0123456789ABCDEF"; b[0] = '0'; b[1] = 'x'; for (int i = 0; i < 8; i++) b[2 + i] = h[(v >> (28 - 4 * i)) & 15u]; b[10] = 0; say(b); }
static void ms_set(uint32_t bit)
{
    unsigned i = 0; if (g_ms & bit) return; g_ms |= bit;
    if (!g_uart_ok) return;
    while (i < 14u && (1u << i) != bit) i++;
    say("MS "); say(i < 14u ? k_msn[i] : "?"); say("\r\n");
}
static void ms_catchup(void) { say("MS CATCHUP "); sayhex(g_ms); say("\r\n"); }
/* Watchdog policy (R20, evidence S: stock enables the watchdog after FPGA init with interval 0xB and feeds it from the main loop when the 2 s software timer 0x8009E858 (period 2,000,000 us,
 * set at 0x80015754) expires, plus inside long UI/boot loops 0x800015C4/0x8000EC10; the seconds value of interval 0xB is U (generic table: ~16 s)). Native: one feed per second from the main loop only.
 *  - healthy (RUN / NO_CONFIG) or peripheral failures that do not set APP_FAULT (USB, NOR, LCD handled elsewhere): feed.
 *  - recoverable application fault (APP_FAULT with the FPGA link verified): feed while at most 5 bounded recovery attempts (1 per second, app_clear_fault) are made; 30 healthy seconds reset the budget.
 *  - unrecoverable (FPGA link never verified) or recovery budget exhausted: stop feeding -> the watchdog resets the unit (a reset loop here is deliberate and visible, never hidden by feeding).
 * Exceptions never feed. Shutdown stops feeding only as its explicit step. */
static uint32_t g_wd_t0, g_flt_seen; static unsigned g_wd_on, g_rec_tries, g_ok_ticks;   /* volatile state: a watchdog reset restores g_rec_tries to 0 (the budget is PER BOOT, not a lifetime bound); nothing is persisted */
static void wd_service(void)
{
    if (!g_wd_on || g_wd_stop) return;
    if ((uint32_t)(g_wd_t0 - now_fn()) < 3000000u) return;
    g_wd_t0 = now_fn();
    if (g_app.phase == APP_FAULT) {
        g_ok_ticks = 0;
        if (!g_app.link_ok || g_rec_tries >= 5u) return;                          /* unrecoverable / exhausted: no feed */
        g_rec_tries++; (void)app_clear_fault(&g_app); g_flt_seen = g_app.faults;      /* each attempt consumes budget whatever its result; a failed attempt leaves APP_FAULT, so the next tick tries again until 5 are used */
    } else if (g_rec_tries) {
        if (g_app.faults != g_flt_seen) { g_flt_seen = g_app.faults; g_ok_ticks = 0; }     /* a new fault since the last tick is not a healthy second */
        else if (++g_ok_ticks >= 30u) { g_rec_tries = 0; g_ok_ticks = 0; }
    }
    plat_wdog_feed();
}
int main(void)
{
    g_ms = BOOT_ENTRY;
    plat_wdog_feed();                                                             /* harmless when disabled; boot0's state is unknown */
    if (plat_clock_init()) return 4;                                              /* PLL lock timeout: bounded failure, nothing else touched */
    g_ms |= BOOT_CLOCK;
    plat_vectors_install();                                                       /* exceptions park without feeding the watchdog */
#ifndef V10_NO_MMU
    plat_mmu_table(__ttb); plat_mmu_enable(__ttb);                                /* stock-equal map: DRAM write-through cacheable, all else uncached (MMIO/USB FIFO/LCD safe); no DMA is used, so no cache maintenance */
    g_ms |= BOOT_MMU;                                                             /* table built and MMU enabled (CP15 write completed; the first access after enabling is the next statement) */
#endif
    g_ms |= BOOT_MEM;                                                             /* BSS zeroed by _start, vectors installed, translation table built */
#ifndef V10_NO_LATCH
    plat_latch_assert();                                                          /* stock 0x8001A17C: PE6 output, high (role U) */
#ifndef V10_NO_PE6_PULSE
    plat_latch_release();                                                         /* stock 0x8001D6F4(0) right after: PE6 low until timer1/UART2/banner/SPI0 pins/PWM pins are initialised (R20: reproduced, the unexplained pulse may reset an external device) */
#endif
#endif
    life_init(&g_life);
    if (f1c_timer1_init()) return 1;
    f1c_pio_config(F1C_PORT_D, 0x6000u, 3, F1C_PULL_DOWN);
    g_uart_ok = (f1c_uart_init(2, STOCK_CPU_HZ, 115200) == 0);
    ms_catchup();
#ifdef V10_DIAG
    say("\r\nDSO2512G V10 NATIVE R25 DIAG BUILD (NOT HARDWARE VALIDATED)\r\n");
#else
    say("\r\nDSO2512G V10 NATIVE R25 (NOT HARDWARE VALIDATED)\r\n");
#endif
#ifndef V10_NO_LATCH
    plat_latch_assert();                                                          /* stock 0x8001D6F4(1) after the pin/timer/UART init: PE6 high; stays high */
#endif
    if (v10_lcd_start()) { say("FAIL LCD\r\n"); return 2; }
    (void)lcd_fill_rect(&v10_lcd_backend, 0, 0, LCD_W, LCD_H, 0x0000); ms_set(BOOT_LCD);
    if (f1c_pwm1_init(10000u, POLL)) { say("FAIL PWM\r\n"); return 3; }
    f1c_pio_config(F1C_PORT_F, 0x20u, 4, F1C_PULL_NONE);
    if (f1c_pwm1_set_percent(10000u, 50u, POLL)) { say("FAIL PWM\r\n"); return 3; }
    plat_wdog_feed();
    int r = v10_fpga_init(); if (!r) ms_set(BOOT_FPGA_XPORT);
    if (!r) r = app_init(&g_app, &v10_fpga_ops);
    if (!r && g_app.link_ok) ms_set(BOOT_FPGA_LINK);
    if (!r) { int nr = nor_ro_init(); if (nr) { ms_set(BOOT_NOR_FAIL); say("FAIL NOR INIT\r\n"); } if (!app_load_persistent(&g_app, nr ? 0 : nor_ro_read, ACQ_TB_REG7_DEFAULT_CLOCK)) { (void)app_set_hw(&g_app, &g_pd, now_fn); app_set_rec_reader(&g_app, nr ? 0 : nor_ro_read); app_set_keys(&g_app, &g_khw); } else say("PERSIST GATED\r\n"); }      /* R13: READ-ONLY flash (settings 0x2B0000, calibration 0x2B1000); never written; failure -> gated */
    else { g_app.phase = APP_FAULT; g_app.last_err = r; }
    plat_wdog_feed(); plat_wdog_enable(); g_wd_t0 = now_fn(); g_wd_on = 1;           /* stock order: watchdog after FPGA init */
    plat_lradc_init();                                                            /* stock 0x80014BC0, after the watchdog */
    say(r ? "FPGA FAIL\r\n" : "FPGA LINK OK\r\n");
    f1c_pio_config(F1C_PORT_D, 0x1800u, F1C_MODE_IN, F1C_PULL_DOWN);              /* PD11/PD12 inputs only, as stock 0x80012520 */
    if (app_usb_init(&g_usb, &g_app, now_fn)) { ms_set(BOOT_USB_FAIL); say("USB INACTIVE\r\n"); } else { ms_set(BOOT_USB); say("USB CDC READY (UNVALIDATED)\r\n"); }      /* R16: failure leaves the instrument running */
    g_app.bat_read = bat_rd;                                                      /* R19: wired only after plat_lradc_init; power.c ignores the first samples and needs 3 consecutive low ones */
    unsigned last = 0xFFu; uint32_t shown = 0xFFFFFFFFu, kseen = 0, pkseen = 0; ms_set(BOOT_LOOP);
    for (;;) {
        wd_service();
        if (g_app.phase == APP_FAULT && !(g_ms & BOOT_FAULT)) { ms_set(BOOT_FAULT); say("FAULT err="); sayhex((uint32_t)g_app.last_err); say("\r\n"); }
        if (g_app.fe_ready) ms_set(BOOT_FE_READY);
        if (g_app.ses.state == ACQ_READY) ms_set(BOOT_ACQ_READY);
        g_app.boot_ms = g_ms;
#ifdef V10_DIAG
        { static uint32_t fr_s; static int le_s; static uint8_t ph_s, di_s;   /* DIAG build only: observation, no control-flow change; zero-initialised (.data must stay empty) */
          if (!di_s) { di_s = 1; fr_s = 0xFFFFFFFFu; ph_s = 0xFF; }
          if (g_app.frames != fr_s) { fr_s = g_app.frames; say("D CAP "); sayhex(fr_s); say(" WFERR "); sayhex((uint32_t)g_app.wf_err); say("\r\n"); }
          if (g_app.last_err != le_s) { le_s = g_app.last_err; say("D LASTERR "); sayhex((uint32_t)le_s); say("\r\n"); }
          if ((uint8_t)g_app.phase != ph_s) { ph_s = (uint8_t)g_app.phase; say("D PHASE "); sayhex(ph_s); say("\r\n"); } }
#endif
        if (g_app.key_events != kseen) { kseen = g_app.key_events; say("KEY "); sayhex(g_app.key_last); say("\r\n"); }   /* read-only key diagnostics: event code of every decoded key (physical key observation sheet) */
        if (g_app.pk_short + g_app.pk_long != pkseen) { pkseen = g_app.pk_short + g_app.pk_long; say(g_app.pk_req ? "PWRKEY LONG (request only)\r\n" : "PWRKEY SHORT\r\n"); }
        if (!g_halt) (void)app_step(&g_app);                                      /* bounded; no-op without configuration */
        if (g_app.pw.shutdown_req && g_life.state == LIFE_RUN) {
            unsigned lr = g_app.pw.low_conf ? LR_LOW_BATTERY : LR_AUTO_OFF;
#ifdef V10_SHUTDOWN_ENABLE
            say("SHUTDOWN\r\n"); (void)life_shutdown(&g_life, &g_lh, lr);
#else
            (void)life_shutdown(&g_life, 0, lr); say("SHUTDOWN REQUEST (UNSUPPORTED: not executed)\r\n");   /* recorded only; the instrument keeps running */
#endif
        }
        unsigned d = v10_panel_direct();                                          /* read-only row sample; key meaning is U */
        if (d != last) { last = d; say(d ? "ROW ACTIVE\r\n" : "ROWS IDLE\r\n"); }
        if (g_app.frames + g_app.wf_frames + g_app.key_events + g_app.set_epoch != shown || g_app.phase != APP_RUN) { if (g_app.frames + g_app.wf_frames + g_app.key_events + g_app.set_epoch != shown || shown == 0xFFFFFFFFu) { shown = g_app.frames + g_app.wf_frames + g_app.key_events + g_app.set_epoch; (void)app_view_draw(&g_app, &v10_lcd_backend); if (!g_app.frames) { char t[12]; static const char hx[] = "0123456789ABCDEF"; static const char pf[] = "BOOT 0x"; for (int i = 0; i < 7; i++) t[i] = pf[i]; for (int i = 0; i < 4; i++) t[7 + i] = hx[(g_ms >> (12 - 4 * i)) & 15u]; t[11] = 0; if (!g_app.gen_page) (void)gfx_text(&v10_lcd_backend, 4, 225, t, 1, 0xFFFF, 0x0000);   /* FW-DEV-02: y 225..231 ends above the link line at y = 233 (EMU-02 overlap); no capture exists yet so the stats lines at y = 218/227 are empty */ } } }
        { uint32_t t0 = now_fn(); do { app_usb_service(&g_usb); } while ((uint32_t)(t0 - now_fn()) < 60000u); }      /* R16: 20 ms pacing replaced by a USB-servicing wait (3 MHz down counter); each service call is bounded */
    }
}
