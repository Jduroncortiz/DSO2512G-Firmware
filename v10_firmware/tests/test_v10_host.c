/* Deterministic host tests of the V10 shared/board drivers against a RECORDING register image (not an instrument model):
 * they check that the driver produces the bus waveform the stock ARM routines produce (derived from their instructions) and that the init
 * table equals skysurf's published event list. Build with -DF1C_HOST_TEST, ASan/UBSan. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "f1c100s_pio.h"
#include "f1c100s_timer.h"
#include "lcd_ctrl.h"
#include "board_pins.h"
extern const struct lcd_backend v10_lcd_backend;
int v10_lcd_gpio_init(void); void v10_panel_init(void); void v10_panel_shift24(uint32_t); int v10_panel_scan(void); unsigned v10_panel_direct(void);
static uint32_t mem[0x400];            /* 0x01C20800.. image, word indexed from 0x01C20800 */
static uint32_t log_a[200000], log_v[200000]; static size_t nlog;
static int key_col = -1, key_row = 0;  /* test fixture: which matrix key is "pressed" (0 = none) */
static uint32_t sel_byte = 0xFF, acc, pdv, tmr[1];
static int stall_counter, stall_reload;
static uint32_t cur = 0xFFFFFFFFu;     /* deterministic clock stub: timer1 CUR counts down 300 ticks per read */
static int idx(uint32_t a) { return (int)((a - 0x01C20800u) / 4u); }
uint32_t f1c_rd32(uint32_t a)
{
    if (a == 0x01C20C28u) { if (!stall_counter) cur -= 300u; return cur; }
    if (a == 0x01C20C20u) return tmr[0];
    if (a == F1C_PIO_DAT(3) && key_col >= 0) {                               /* PD11/PD12 follow the selected column (fixture) */
        uint32_t v = mem[idx(a)] & ~0x1800u;
        if (!(sel_byte & (1u << key_col))) v |= key_row == 1 ? 0x800u : 0x1000u;
        return v;
    }
    return mem[idx(a)];
}
void f1c_wr32(uint32_t a, uint32_t v)
{
    if (nlog < 200000) { log_a[nlog] = a; log_v[nlog++] = v; }
    if (a == 0x01C20C20u) { if (!stall_reload) { v &= ~2u; } tmr[0] = v; return; }   /* reload completes immediately */
    if (a == 0x01C20C24u) { return; }
    mem[idx(a)] = v;
    if (a == F1C_PIO_DAT(3)) {                                               /* shift-chain fixture: track clock/latch edges */
        if (!(pdv & 0x80000u) && (v & 0x80000u)) acc = (acc << 1) | ((v >> 17) & 1u);
        if (!(pdv & 0x40000u) && (v & 0x40000u)) { sel_byte = (acc >> 16) & 0xFFu; acc = 0; }
        pdv = v;
    }
}
uint8_t f1c_rd8(uint32_t a) { (void)a; return 0; }
uint16_t usb_rd16(uint32_t a) { (void)a; return 0; }
void usb_wr16(uint32_t a, uint16_t v) { (void)a; (void)v; }
void f1c_wr8(uint32_t a, uint8_t v) { (void)a; (void)v; }
static int fails;
#define CHECK(c, m) do { if (!(c)) { printf("FAIL %s (line %d)\n", m, __LINE__); fails++; } } while (0)
struct ev { int rs, d, cs; };
static struct ev evs[100000]; static size_t nev;
static void decode_lcd(size_t from)       /* WR (PD8) rising edges on PD_DAT => bus events */
{
    nev = 0; uint32_t pv = 0; int first = 1;
    for (size_t i = from; i < nlog; i++) if (log_a[i] == F1C_PIO_DAT(3)) {
        uint32_t v = log_v[i];
        if (!first && !(pv & 0x100u) && (v & 0x100u)) { evs[nev].rs = (v >> 9) & 1; evs[nev].d = v & 0xFF; evs[nev].cs = (v >> 10) & 1; nev++; }
        pv = v; first = 0;
    }
}
static void t_pio(void)
{
    memset(mem, 0, sizeof mem); nlog = 0;
    mem[idx(F1C_PIO_CFG(3, 1))] = 0xFFFFFFFFu; mem[idx(F1C_PIO_CFG(3, 2))] = 0x5A5A5A5Au;
    f1c_pio_config(3, 0x7FFu, 1, 0);
    CHECK(mem[idx(F1C_PIO_CFG(3, 0))] == 0x11111111u, "CFG0 = 8 outputs");
    CHECK(mem[idx(F1C_PIO_CFG(3, 1))] == 0xFFFFF111u, "CFG1 only PD8-10 changed");
    CHECK(mem[idx(F1C_PIO_CFG(3, 2))] == 0x5A5A5A5Au, "CFG2 untouched");
    CHECK(mem[idx(F1C_PIO_PUL(3, 0))] == 0u && mem[idx(F1C_PIO_PUL(3, 1))] == 0u, "no pull");
    f1c_pio_config(5, 0x20u, 4, 0);                                              /* PF5 alt 4 (PWM1) */
    CHECK(mem[idx(F1C_PIO_CFG(5, 0))] == 0x00400000u, "PF5 mode 4 in CFG0 nibble 5");
    f1c_pio_config(4, 0x1000u, 4, 2);                                            /* PE12 alt 4, pull 2 */
    CHECK(mem[idx(F1C_PIO_CFG(4, 1))] == 0x00040000u && mem[idx(F1C_PIO_PUL(4, 0))] == 0x02000000u, "PE12 CFG1 nibble 4, PUL0 pair 12");
    CHECK(F1C_PIO_PORT(3) == 0x01C2086Cu && F1C_PIO_DAT(3) == 0x01C2087Cu && F1C_PIO_PORT(4) == 0x01C20890u && F1C_PIO_PORT(5) == 0x01C208B4u && F1C_PIO_DAT(4) == 0x01C208A0u, "port bases equal stock literals");
}
static void t_lcd(void)
{
    memset(mem, 0, sizeof mem); nlog = 0;
    CHECK(v10_lcd_gpio_init() == 0, "gpio init succeeds");
    CHECK(mem[idx(F1C_PIO_CFG(3, 0))] == 0x11111111u && (mem[idx(F1C_PIO_DAT(3))] & 0x700u) == 0x700u, "gpio init: outputs, CS/WR/RS high");
    size_t s = nlog; CHECK(lcd_init(&v10_lcd_backend) == 0, "LCD init succeeds"); decode_lcd(s);
    size_t k = 0, ne = 0; for (unsigned i = 0; i < lcd_init_seq_len; i++) if (lcd_init_seq[i].kind != 2) ne++;
    CHECK(nev == ne && ne == 80, "80 bus events (81 table entries incl. 1 delay)");
    for (unsigned i = 0; i < lcd_init_seq_len && k < nev; i++) if (lcd_init_seq[i].kind != 2) {
        CHECK(evs[k].rs == lcd_init_seq[i].kind && evs[k].d == lcd_init_seq[i].val && evs[k].cs == 0, "event matches table with CS low at WR edge"); k++; }
    CHECK(lcd_init_seq_len == 81 && lcd_init_seq[0].val == 0xFE && lcd_init_seq[lcd_init_seq_len - 1].val == 0x29, "table: 81 events, first FE, last 29");
    CHECK((mem[idx(F1C_PIO_DAT(3))] & 0x400u) != 0, "CS high after command/data");
    s = nlog; CHECK(lcd_window(&v10_lcd_backend, 0x10, 0x20, 0x130, 0xC0) == 0, "window ok"); decode_lcd(s);
    static const int exp[][2] = { {0,0x2A},{1,0x00},{1,0x10},{1,0x01},{1,0x3F},{0,0x2B},{1,0x00},{1,0x20},{1,0x00},{1,0xDF} };
    CHECK(nev == 10, "window = 10 bus events"); for (size_t i = 0; i < nev && i < 10; i++) CHECK(evs[i].rs == exp[i][0] && evs[i].d == exp[i][1], "window bytes");
    CHECK(lcd_window(&v10_lcd_backend, 300, 0, 21, 1) == -1 && lcd_window(&v10_lcd_backend, 0, 0, 0, 1) == -1 && lcd_window(&v10_lcd_backend, 320, 0, 1, 1) == -1, "window bounds");
    s = nlog; CHECK(lcd_fill_rect(&v10_lcd_backend, 0, 0, 3, 2, 0xA55A) == 0, "fill"); decode_lcd(s);
    CHECK(nev == 10 + 1 + 12, "window + RAMWR + 6 pixels * 2 bytes");
    for (size_t i = 11; i < nev; i += 2) CHECK(evs[i].d == 0xA5 && evs[i + 1].d == 0x5A && evs[i].rs == 1 && evs[i].cs == 0, "pixel hi/lo with RS=1, CS=0");
    CHECK(evs[10].rs == 0 && evs[10].d == 0x2C, "RAMWR before stream");
    CHECK((mem[idx(F1C_PIO_DAT(3))] & 0x400u) != 0, "CS high after stream");
}
static void t_timer(void)
{
    nlog = 0; CHECK(f1c_timer1_init() == 0, "timer init succeeds");
    CHECK(log_a[0] == 0x01C20C24u && log_v[0] == 0xFFFFFFFFu && log_a[1] == 0x01C20C20u && log_v[1] == 0x34u && log_v[2] == 0x36u && log_v[nlog - 1] == 0x35u, "timer1 init writes: INTV, 0x34, 0x36, enable");
    uint32_t t0 = cur; CHECK(f1c_delay_ms(1) == 0, "delay ms succeeds"); CHECK(t0 - cur >= 3000u, "delay_ms(1) waits >= 3000 ticks");
    t0 = cur; CHECK(f1c_delay_us(10) == 0, "delay us succeeds"); CHECK(t0 - cur >= 30u, "delay_us(10) waits >= 30 ticks");
    cur = 50; CHECK(f1c_delay_ms(1) == 0, "delay crosses counter wrap");
    CHECK(f1c_delay_ms(UINT32_MAX) == F1C_TIMER_RANGE && f1c_delay_us(UINT32_MAX) == F1C_TIMER_RANGE, "multiplication overflow rejected");
    stall_reload = 1; CHECK(f1c_timer1_init() == F1C_TIMER_TIMEOUT, "reload timeout"); stall_reload = 0;
    stall_counter = 1; CHECK(f1c_delay_us(0) == 0 && f1c_delay_us(10) == F1C_TIMER_TIMEOUT, "zero and stalled counter");
    CHECK(v10_lcd_gpio_init() == F1C_TIMER_TIMEOUT, "LCD GPIO delay failure propagated");
    nlog = 0; CHECK(lcd_init(&v10_lcd_backend) == F1C_TIMER_TIMEOUT, "LCD table delay failure propagated");
    decode_lcd(0); CHECK(nev > 0 && !(evs[nev-1].rs == 0 && evs[nev-1].d == 0x29), "display-on not sent after delay failure");
    stall_counter = 0; CHECK(f1c_timer1_init() == 0, "timer init after fault");
}
static void t_panel(void)
{
    memset(mem, 0, sizeof mem); nlog = 0; v10_panel_init();
    CHECK(mem[idx(F1C_PIO_CFG(3, 2))] == 0x00000111u << 4 /*PD17..19 = nibbles 1..3 of CFG2*/ && (mem[idx(F1C_PIO_DAT(3))] & 0xE0000u) == 0, "panel outputs low");
    nlog = 0; v10_panel_shift24(0xA5C3F0u);
    uint32_t bits = 0; int n = 0, latch = 0; uint32_t pv = 0;
    for (size_t i = 0; i < nlog; i++) { uint32_t v = log_v[i];
        if (!(pv & 0x80000u) && (v & 0x80000u)) { bits = (bits << 1) | ((v >> 17) & 1u); n++; }
        if (!(pv & 0x40000u) && (v & 0x40000u)) latch++;
        pv = v; }
    CHECK(n == 24 && latch == 1, "24 clocks, 1 latch");
    /* order: byte 0 (0xF0.. no: word low byte 0xF0) first, MSB first */
    CHECK(bits == ((0xF0u << 16) | (0xC3u << 8) | 0xA5u), "first byte sent = low byte, MSB first");
}
static void t_scan(void)
{
    for (int row = 1; row <= 2; row++) for (int col = 0; col < 8; col++) {
        memset(mem, 0, sizeof mem); sel_byte = 0; acc = 0; pdv = 0; key_col = col; key_row = row;
        CHECK(v10_panel_scan() == row * 8 - 8 + col + 2, "scan returns row*8-8+col+2");
        CHECK(sel_byte == 0, "scan restores idle column byte");
    }
    key_col = -1; memset(mem, 0, sizeof mem); CHECK(v10_panel_scan() == 0, "no key => 0");
    key_col = 2; key_row = 1; sel_byte = 0; stall_counter = 1;
    CHECK(v10_panel_scan() == F1C_TIMER_TIMEOUT && sel_byte == 0, "scan timeout and idle restore");
    stall_counter = 0; key_col = -1;
    mem[idx(F1C_PIO_DAT(3))] = 0x800; CHECK(v10_panel_direct() == 1, "direct PD11"); mem[idx(F1C_PIO_DAT(3))] = 0x1000; CHECK(v10_panel_direct() == 2, "direct PD12"); mem[idx(F1C_PIO_DAT(3))] = 0; CHECK(v10_panel_direct() == 0, "direct none");
}
int main(void) { t_pio(); t_lcd(); t_timer(); t_panel(); t_scan(); puts(fails ? "FAILURES" : "ALL V10 HOST TESTS PASS"); return fails != 0; }
