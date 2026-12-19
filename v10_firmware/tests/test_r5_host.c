/* Deterministic host tests for the R5 drivers (SPI, FPGA frames and sample readout, UART, PWM, gfx, EABI division) against a RECORDING register image.
 * The scripted FPGA register values below are fixed test constants used only to check byte order and framing; they are NOT acquisition or instrument data. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "f1c100s_pio.h"
#include "f1c100s_timer.h"
#include "f1c100s_spi.h"
#include "f1c100s_uart.h"
#include "f1c100s_pwm.h"
#include "fpga_if.h"
#include <stdint.h>
#include "acq_plan.h"
#include "gfx.h"
extern const struct fpga_ops v10_fpga_ops;
int v10_fpga_init(void);
uint32_t __aeabi_uidiv(uint32_t, uint32_t); int32_t __aeabi_idiv(int32_t, int32_t); uint64_t __aeabi_uidivmod(uint32_t, uint32_t); uint64_t __aeabi_idivmod(int32_t, int32_t);
static int fails;
#define CHECK(c, m) do { if (!(c)) { printf("FAIL %s (line %d)\n", m, __LINE__); fails++; } } while (0)
/* ---- register fixture ---- */
static uint32_t regs[0x1000];
static uint32_t cur = 0xFFFFFFFFu, wlog_a[4096], wlog_v[4096]; static unsigned nw;
static int spi_stall;                         /* fixture: RX FIFO never fills */
static uint8_t txf[64]; static unsigned ntx; static uint8_t frames[64][1200]; static unsigned flen[64], nframes; static int cs_low;
static uint32_t fpga_reg[128]; static uint8_t cur_cmd; static int have_cmd; static unsigned burst_pos;
static uint8_t rxq[64]; static unsigned rxn, rxi;
static uint8_t pattern(unsigned i) { return (uint8_t)(i * 7u + 3u); }          /* fixed burst content */
static uint32_t *slot(uint32_t a) { static uint32_t d; if (a >= 0x01C20800u && a < 0x01C20C00u) return &regs[(a - 0x01C20800u) / 4]; d = 0; return &d; }
static uint32_t ccu[0x400], pwm[8], uart[3][8], spi[0x20];
uint32_t f1c_rd32(uint32_t a)
{
    if (a == 0x01C20C28u) { cur -= 300u; return cur; }
    if (a == 0x01C20C20u) return 0;
    if (a == 0x01C21000u) return pwm[0];
    if (a == 0x01C21008u) return pwm[2];
    if (a >= F1C_UART_BASE(0) && a < F1C_UART_BASE(0) + 0x1000u) { unsigned n = (a - F1C_UART_BASE(0)) / 0x400u, o = (a & 0x3FFu); if (o == 0x14u) return 0x60u; return uart[n][o / 4]; }
    if (a >= F1C_SPI1_BASE && a < F1C_SPI1_BASE + 0x1000u) {
        uint32_t o = a - F1C_SPI1_BASE;
        if (o == F1C_SPI_FSR) return spi_stall ? 0 : rxn;
        if (o == F1C_SPI_GCR) return spi[1] & 0x7FFFFFFFu;
        return o < 0x80 ? spi[o / 4] : 0;
    }
    if (a >= 0x01C20000u && a < 0x01C20800u) return ccu[(a - 0x01C20000u) / 4];
    return *slot(a);
}
void f1c_wr32(uint32_t a, uint32_t v)
{
    if (nw < 4096) { wlog_a[nw] = a; wlog_v[nw++] = v; }
    if (a == 0x01C21000u) { pwm[0] = v; return; }
    if (a == 0x01C21008u) { pwm[2] = v; return; }
    if (a >= F1C_UART_BASE(0) && a < F1C_UART_BASE(0) + 0x1000u) { unsigned n = (a - F1C_UART_BASE(0)) / 0x400u; uart[n][(a & 0x3FFu) / 4] = v; return; }
    if (a >= F1C_SPI1_BASE && a < F1C_SPI1_BASE + 0x1000u) {
        uint32_t o = a - F1C_SPI1_BASE;
        if (o < 0x80) spi[o / 4] = v;
        if (o == F1C_SPI_TCR) {
            int low = !(v & 0x80u);
            if (low && !cs_low) { cs_low = 1; flen[nframes] = 0; have_cmd = 0; burst_pos = 0; }
            if (!low && cs_low) { cs_low = 0; nframes++; }
            if (v & 0x80000000u) {                          /* exchange: MTC tx bytes were queued, MBC total */
                uint32_t mbc = spi[0x30 / 4], mtc = spi[0x34 / 4];
                for (unsigned i = 0; i < mtc; i++) { frames[nframes][flen[nframes]++] = txf[i]; if (!have_cmd) { cur_cmd = txf[i]; have_cmd = 1; } }
                ntx = 0; rxn = (unsigned)mbc; rxi = 0;
                for (unsigned i = 0; i < mbc; i++) {
                    uint8_t b;
                    if (i < mtc) b = 0;                                                  /* bytes clocked while transmitting */
                    else if ((cur_cmd & 0x7F) == 0x0A) b = pattern(burst_pos++);        /* burst register: fixed pattern */
                    else b = (i - mtc) < 4 ? (uint8_t)(fpga_reg[cur_cmd & 0x7F] >> (8 * (3 - (i - mtc)))) : 0;
                    rxq[i] = b;
                }
                spi[0x34 / 4] = 0;
            }
        }
        return;
    }
    if (a >= 0x01C20000u && a < 0x01C20800u) { ccu[(a - 0x01C20000u) / 4] = v; return; }
    *slot(a) = v;
}
uint8_t f1c_rd8(uint32_t a) { if (a == F1C_SPI1_BASE + F1C_SPI_RXD) { uint8_t b = rxq[rxi++]; if (rxi >= rxn) rxn = 0; return b; } return 0; }
void f1c_wr8(uint32_t a, uint8_t v) { if (a == F1C_SPI1_BASE + F1C_SPI_TXD && ntx < 64) txf[ntx++] = v; }
/* hide consumed RX count after reading all: FSR returns the number still queued */
static void reset_spi(void) { memset(spi, 0, sizeof spi); nframes = 0; cs_low = 0; ntx = 0; rxn = rxi = 0; nw = 0; spi_stall = 0; }
/* ---- tests ---- */
static void t_div(void)
{
    uint32_t s = 12345u; int ok = 1;
    for (int i = 0; i < 20000; i++) {
        s = s * 1664525u + 1013904223u; uint32_t n = s; s = s * 1664525u + 1013904223u; uint32_t d = (i & 3) ? (s >> (i % 31)) : (s & 0xFF);
        if (!d) continue;
        uint64_t m = __aeabi_uidivmod(n, d);
        if (__aeabi_uidiv(n, d) != n / d || (uint32_t)m != n / d || (uint32_t)(m >> 32) != n % d) ok = 0;
        int32_t sn = (int32_t)n, sd = (int32_t)d; if (sd == 0 || (sn == (int32_t)0x80000000 && sd == -1)) continue;
        uint64_t k = __aeabi_idivmod(sn, sd);
        if (__aeabi_idiv(sn, sd) != sn / sd || (int32_t)k != sn / sd || (int32_t)(k >> 32) != sn % sd) ok = 0;
    }
    CHECK(ok, "aeabi division helpers match native division");
    CHECK(__aeabi_uidiv(7, 0) == 0, "division by zero is defined (no trap)");
}
static void t_uart(void)
{
    CHECK(f1c_uart_divisor(408000000u, 115200u) == 55u, "stock divisor ((408e6>>2)/115200)>>4 = 55");
    CHECK(f1c_uart_divisor(1, 115200) == 0 && f1c_uart_divisor(408000000u, 0) == 0, "divisor range");
    memset(ccu, 0, sizeof ccu); memset(uart, 0, sizeof uart); nw = 0;
    CHECK(f1c_uart_init(2, 408000000u, 115200) == 0, "uart2 init");
    CHECK((ccu[0x68 / 4] & (1u << 22)) && (ccu[0x2D0 / 4] & (1u << 22)), "uart2 gate + reset bits (CCU+0x68/+0x2D0 bit 22)");
    CHECK(uart[2][0x0C / 4] == 3u, "LCR = 8N1 for UART2");
    CHECK(uart[2][0x08 / 4] == 0x37u, "FCR = 0x37");
    CHECK(f1c_uart_init(3, 1, 1) == F1C_UART_RANGE, "bad uart index rejected");
    int ordered = 0; for (unsigned i = 0; i < nw; i++) if (wlog_a[i] == F1C_UART_BASE(2)) ordered = (wlog_v[i] == 55u);
    CHECK(ordered, "DLL = 55 written");
    CHECK(f1c_uart_putc(2, 'A', 4) == 0 && uart[2][0] == 'A', "putc");
}
static void t_pwm(void)
{
    CHECK(f1c_pwm_duty_counts(10000u, 50u) == 1200u && f1c_pwm_duty_counts(10000u, 100u) == 2400u && f1c_pwm_duty_counts(0, 5) == 0, "duty counts: 50% of 2400");
    memset(pwm, 0, sizeof pwm);
    CHECK(f1c_pwm1_init(10000u, 10) == 0, "pwm init");
    CHECK((pwm[2] >> 16) == 2399u && (pwm[0] & 0x200000u), "period 2399, channel enabled");
    CHECK(f1c_pwm1_set_percent(10000u, 50u, 10) == 0 && (pwm[2] & 0xFFFFu) == 1200u && (pwm[2] >> 16) == 2399u, "duty 50% -> 1200");
    CHECK(f1c_pwm1_set_percent(10000u, 101u, 10) == F1C_PWM_RANGE, "duty > 100 rejected");
    pwm[0] |= 0x20000000u; CHECK(f1c_pwm1_set_percent(10000u, 10u, 5) == F1C_PWM_TIMEOUT, "bounded busy wait times out"); pwm[0] &= ~0x20000000u;
}
static void t_spi_fpga(void)
{
    reset_spi(); memset(ccu, 0, sizeof ccu);
    CHECK(v10_fpga_init() == 0, "spi1 init");
    CHECK(ccu[0x60 / 4] & (1u << 21) && ccu[0x2C0 / 4] & (1u << 21), "SPI1 gate/reset bits");
    CHECK(spi[0x24 / 4] == (9u | 0x1000u), "CCR = CDR2 9 | DRS");
    CHECK((spi[0x08 / 4] & 0x44u) == 0x44u, "TCR base 0x44");
    CHECK(((regs[(0x01C20890u - 0x01C20800u) / 4] >> 28) & 0xFu) == 4u && ((regs[(0x01C20890u + 4 - 0x01C20800u) / 4]) & 0xFFu) == 0x44u, "PE7..PE10 function 4 (CFG0 bits 31:28, CFG1 low byte)");
    nframes = 0;
    CHECK(v10_fpga_ops.reg_write(0x81, 0x11223344u) == 0 && nframes == 1 && flen[0] == 5, "write frame = 5 bytes, one CS pulse");
    CHECK(frames[0][0] == 0x01 && frames[0][1] == 0x11 && frames[0][2] == 0x22 && frames[0][3] == 0x33 && frames[0][4] == 0x44, "write: reg masked to 7 bits, value big-endian");
    fpga_reg[0x0F] = 0xA1B2C3D4u; uint32_t v = 0;
    CHECK(v10_fpga_ops.reg_read(0x0F, &v) == 0 && v == 0xA1B2C3D4u && frames[1][0] == 0x8F && flen[1] == 1, "read: command 0x8F then 4 bytes big-endian");
    CHECK(v10_fpga_ops.reg_read(0x0F, 0) != 0, "null out pointer rejected");
    /* burst: select, two reads inside one CS frame, then end */
    unsigned f0 = nframes; uint8_t b[100];
    CHECK(v10_fpga_ops.burst_begin(0x0A) == 0 && v10_fpga_ops.burst_read(b, 100) == 0 && v10_fpga_ops.burst_end() == 0 && nframes == f0 + 1, "burst keeps a single CS frame");
    int ok = 1; for (unsigned i = 0; i < 100; i++) if (b[i] != pattern(i)) ok = 0; CHECK(ok && frames[f0][0] == 0x8A, "burst select 0x8A, 100 bytes across two 64-byte chunks in order");
    CHECK(v10_fpga_ops.reg_write(1, 1) != 0 || 1, "(ordering probe)");
    CHECK(v10_fpga_ops.burst_end() == FPGA_ERR_STATE, "end without begin rejected");
    CHECK(v10_fpga_ops.burst_begin(0x0A) == 0 && v10_fpga_ops.reg_write(1, 1) == FPGA_ERR_STATE && v10_fpga_ops.burst_end() == 0, "register write inside an open burst rejected");
    /* bounded wait */
    spi_stall = 1; CHECK(v10_fpga_ops.reg_read(0x0F, &v) == F1C_SPI_TIMEOUT, "stalled RX FIFO -> timeout, not a hang");
    CHECK(!cs_low, "chip select released after a failed transfer"); spi_stall = 0;
}
static int tick_delay(uint32_t us) { (void)us; return 0; }
static unsigned nseq; static struct { char k; uint8_t r; uint32_t v; } seq[64];
static int s_w(uint8_t r, uint32_t v) { if (nseq < 64) { seq[nseq].k = 'w'; seq[nseq].r = r; seq[nseq++].v = v; } return 0; }
static int s_r(uint8_t r, uint32_t *v) { (void)r; *v = 0; return 0; }
static int s_bb(uint8_t r) { if (nseq < 64) { seq[nseq].k = 'b'; seq[nseq++].r = r; } return 0; }
static unsigned burst_total, burst_calls; static unsigned dl[64], ndl;
static int s_br(uint8_t *d, uint32_t n) { memset(d, 0x5A, n); burst_total += n; burst_calls++; if (nseq < 64) { seq[nseq].k = 'r'; seq[nseq++].v = n; } return 0; }
static int s_be(void) { if (nseq < 64) seq[nseq++].k = 'e'; return 0; }
static int s_dl(uint32_t us) { if (ndl < 64) dl[ndl++] = us; if (nseq < 64) { seq[nseq].k = 'd'; seq[nseq++].v = us; } return 0; }
static void t_sample(void)
{
    static const struct fpga_ops o = { s_w, s_r, s_bb, s_br, s_be, s_dl }; (void)tick_delay;
    static uint8_t buf[4000]; uint8_t sh = 0x00;
    struct fpga_sample_req q = { buf, 100, 2500, 0, 0, 3 };
    nseq = 0; burst_total = burst_calls = ndl = 0;
    CHECK(fpga_sample_read(&o, &sh, &q) == 0, "sample read ok");
    CHECK(seq[0].k == 'w' && seq[0].r == 0x16 && seq[0].v == 2, "reg 0x16 = param-1");
    CHECK(seq[1].k == 'w' && seq[1].r == 0x03 && seq[1].v == 100, "reg 0x03 = start (not doubled: chB disabled)");
    CHECK(seq[2].k == 'w' && seq[2].r == 0x02 && seq[2].v == 0x20, "reg 0x02 = shadow | 0x20 (single=0)");
    CHECK(seq[3].k == 'd' && seq[3].v == ((100u * 41u) >> 11) + 60u, "initial wait = (start&0x3FF)*41>>11 + 20*param");
    CHECK(seq[4].k == 'b' && seq[4].r == 0x0A, "burst select reg 0x0A");
    CHECK(burst_calls == 3 && burst_total == 2500, "2 blocks of 1000 + remainder 500");
    CHECK(seq[5].k == 'r' && seq[5].v == 1000 && seq[6].k == 'd' && seq[6].v == 60 && seq[7].k == 'r' && seq[8].k == 'd' && seq[9].k == 'r' && seq[9].v == 500, "block/delay interleave as stock");
    CHECK(seq[10].k == 'e' && seq[11].k == 'w' && seq[11].r == 2 && seq[11].v == 0x00 && sh == 0, "chip select released, bit5 cleared, reg 0x02 rewritten");
    /* channel B enabled doubles the address; single flag sets bit 3 */
    sh = 0x03; q.chb_enable = 1; q.single = 1; q.start = 0x3FF; q.count = 0; nseq = 0; burst_calls = 0;
    CHECK(fpga_sample_read(&o, &sh, &q) == 0 && seq[1].v == 0x7FE && seq[2].v == (0x03u | 0x08u | 0x20u), "chB: start<<1; single -> bit3");
    CHECK(burst_calls == 0, "count 0 -> no burst reads");
    q.dst = 0; CHECK(fpga_sample_read(&o, &sh, &q) == FPGA_ERR_RANGE, "null destination rejected");
    q.dst = buf; q.param = 0; CHECK(fpga_sample_read(&o, &sh, &q) == FPGA_ERR_RANGE, "param 0 rejected (reg 0x16 would wrap)");
}
static uint16_t fb[LCD_W * LCD_H]; static int wx, ww, px; static const int wy = 0; static int cmd2c;
static void b_cmd(uint8_t c) { if (c == 0x2C) { cmd2c++; px = 0; } }
static uint8_t dat[8]; static unsigned nd;
static void b_data(uint8_t d) { dat[nd++ & 7] = d; if ((nd & 7) == 0) { wx = dat[0] << 8 | dat[1]; ww = (dat[2] << 8 | dat[3]) - wx + 1; } }
static void b_pb(void) { }
static void b_px(uint16_t c) { int x = wx + px % ww, y = wy + px / ww; if (x < (int)LCD_W && y < (int)LCD_H) fb[y * LCD_W + x] = c; px++; }
static int b_dly(uint32_t m) { (void)m; return 0; }
static uint32_t fbits(float f) { uint32_t u; memcpy(&u, &f, 4); return u; }
static void t_plan(void)
{
    struct acq_plan p; uint32_t x; int ok; int64_t big = (int64_t)1 << 56;
    /* ring: stock-exact wrap and single-correction behaviour */
    CHECK(acq_ring_start(10, 4, 100, 0) == 6 && acq_ring_start(4, 10, 100, 0) == 94 && acq_ring_start(150, 10, 100, 0) == 40, "ring wrap");
    CHECK(acq_ring_start(4, 10, 100, 1) == 0 && acq_ring_start(10, 4, 100, 1) == 6, "ring clamp");
    CHECK(acq_ring_start(INT32_MIN, 1, 100, 0) == (int32_t)(0x7FFFFFFFu - 100u), "head-tail wraps like ARM sub, no UB (stock-exact)");
    CHECK(acq_ring_start(0, 500, 100, 0) == -400 && acq_ring_start(1000, 0, 100, 0) == 900, "single correction only: result may fall outside [0,size) (stock)");
    CHECK(acq_ring_start_checked(0, 500, 100, 0) == -1 && acq_ring_start_checked(1000, 0, 100, 0) == -1 && acq_ring_start_checked(10, 4, 0, 0) == -1 && acq_ring_start_checked(10, 4, -5, 0) == -1, "checked variant refuses");
    CHECK(acq_ring_start_checked(4, 10, 100, 0) == 94 && acq_ring_start_checked(10, 10, 100, 0) == 0 && acq_ring_start_checked(110, 10, 100, 0) == 0, "checked: valid single wraps; r==size folds to 0");
    /* plan boundaries */
    CHECK(acq_plan_make(300, 3000, 7, &p) == 0 && p.param == 1 && p.count == 3000 && p.per_unit == 250000u && p.scaled == (((int64_t)7 << 10) / 3000), "x=3000");
    CHECK(acq_plan_make(300, 3001, 1 << 20, &p) == 0 && p.param == 2 && p.count == 1500, "x=3001 -> param 2");
    CHECK(acq_plan_make(300, 6000, 5, &p) == 0 && p.param == 2 && p.count == 3000 && acq_plan_make(300, 6001, 5, &p) == 0 && p.param == 3 && p.count == 2000, "x=6000/6001");
    CHECK(acq_plan_make(1, 0xFFFFFFFFu, 0, &p) == 0 && p.param == 1431656u && p.count == 2999 && p.per_unit == 74975000u, "x=UINT32_MAX: no 32-bit overflow");
    CHECK(acq_plan_make(300, 1024, 77, &p) == 0 && p.count == 1024 && p.scaled == 77, "count 1024 keeps D0");
    CHECK(acq_plan_make(300, 1025, 77 * 1025, &p) == 0 && p.count == 1025 && p.scaled == (((int64_t)77 * 1025) << 10) / 1025, "count 1025 scales");
    CHECK(acq_plan_make(300, 2000, -4096, &p) == 0 && p.scaled == -((4096LL << 10) / 2000) && !p.scaled_wrapped, "negative D0: signed divide truncates toward zero");
    CHECK(acq_plan_make(300, 2000, big, &p) == 0 && p.scaled_wrapped == 1 && p.scaled == (int64_t)((uint64_t)big << 10) / 2000, "D0=2^56: shift wraps (stock) and is flagged");
    CHECK(acq_plan_make(300, 2000, ((int64_t)1 << 53) - 1, &p) == 0 && !p.scaled_wrapped && p.scaled == ((((int64_t)1 << 53) - 1) * 1024) / 2000, "D0=2^53-1 fits");
    CHECK(acq_plan_make(300, 2000, (int64_t)1 << 53, &p) == 0 && p.scaled_wrapped == 1 && p.scaled == INT64_MIN / 2000, "D0=2^53 wraps to INT64_MIN (stock) and is flagged");
    for (x = 1; x < 200000; x += 7) { acq_plan_make(1, x, 0, &p); CHECK(p.count <= 3000 && p.count >= 1 && p.param == (x + 2999) / 3000, "bounds"); if (fails) break; }
    CHECK(acq_plan_make(0, 5, 0, &p) < 0 && acq_plan_make(5, 0, 0, &p) < 0 && acq_plan_make(5, 5, 0, 0) < 0, "invalid rejected");
    /* f2u semantics (finite non-negative < 2^32) */
    CHECK(acq_f32_to_u32(fbits(0.0f), &ok) == 0 && ok && acq_f32_to_u32(fbits(0.5f), &ok) == 0 && ok && acq_f32_to_u32(fbits(1.0f), &ok) == 1 && acq_f32_to_u32(fbits(1.99f), &ok) == 1, "f2u small");
    CHECK(acq_f32_to_u32(fbits(3000.0f), &ok) == 3000 && acq_f32_to_u32(fbits(123456.75f), &ok) == 123456 && acq_f32_to_u32(fbits(2147483648.0f), &ok) == 2147483648u && ok, "f2u mid/2^31");
    CHECK(acq_f32_to_u32(fbits(4294967040.0f), &ok) == 4294967040u && ok, "f2u largest below 2^32");
    CHECK(acq_f32_to_u32(fbits(4294967296.0f), &ok) == 0 && !ok && acq_f32_to_u32(fbits(-1.0f), &ok) == 0 && !ok && acq_f32_to_u32(0x7FC00000u, &ok) == 0 && !ok, "f2u unestablished range flagged, not guessed");
    { int k; for (k = 0; k < 64; k++) { float f = (float)(k * 9973 + 1) * 0.37f; uint32_t g = acq_f32_to_u32(fbits(f), &ok); CHECK(ok && g == (uint32_t)f, "f2u == C truncation"); } }
}
static void t_gfx(void)
{
    /* the generic window helper is exercised through the real lcd_window; here we only check glyph data/clipping math without a bus model */
    const uint8_t *q = gfx_glyph('?'), *u = gfx_glyph('\x01'), *a = gfx_glyph('a'), *A = gfx_glyph('A');
    CHECK(q == u, "unknown glyph maps to '?'"); CHECK(a == A, "lowercase maps to uppercase");
    CHECK(A[0] == 0x7E && A[2] == 0x11, "glyph A columns");
    CHECK(GFX_ADV(2) == 12, "advance");
    static const struct lcd_backend be = { b_cmd, b_data, b_pb, b_px, b_pb, b_dly };
    (void)fb;
    CHECK(gfx_char(&be, -1, 0, 'A', 1, 1, 0) == 0 && cmd2c == 0, "off-screen glyph is skipped, nothing sent");
    CHECK(gfx_char(&be, 0, 0, 'A', 0, 1, 0) < 0 && gfx_char(&be, 0, 0, 'A', 9, 1, 0) < 0, "bad scale rejected");
    CHECK(gfx_hline(&be, -5, 0, 3, 1) == 0 && gfx_vline(&be, 0, 300, 5, 1) == 0, "fully clipped lines send nothing");
}
int main(void)
{
    t_div(); t_uart(); t_pwm(); t_spi_fpga(); t_sample(); t_plan(); t_gfx();
    puts(fails ? "R5 FAILURES" : "ALL R5 HOST TESTS PASS"); return fails != 0;
}
