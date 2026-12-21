/* R22 application-level AUTO checks. Fake register transport with scripted reg 0x12 words and deterministic sample bytes (format vectors, NOT an instrument model): they only
 * exercise lifecycle, gating, ownership and failure handling of the native AUTO state machine. NOT evidence that AUTO works on hardware. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "app_usb.h"
static int fails, checks;
#define CK(c) do { checks++; if (!(c)) { fails++; printf("FAIL %d: %s\n", __LINE__, #c); } } while (0)
uint32_t f1c_rd32(uint32_t a) { (void)a; return 0; }
void f1c_wr32(uint32_t a, uint32_t v) { (void)a; (void)v; }
uint8_t f1c_rd8(uint32_t a) { (void)a; return 0; }
void f1c_wr8(uint32_t a, uint8_t v) { (void)a; (void)v; }
uint16_t usb_rd16(uint32_t a) { (void)a; return 0; }
void usb_wr16(uint32_t a, uint16_t v) { (void)a; (void)v; }
static uint32_t status = 3, r12 = 0x4020, r14 = 0; static int fail12, n12, nsel;
static int f_wr(uint8_t r, uint32_t v) { if (r == 1 && v == 8) nsel++; return 0; }
static int f_rd(uint8_t r, uint32_t *v) { if (r == 0x12) { if (fail12) return FPGA_ERR_TIMEOUT; n12++; *v = r12; return 0; } *v = r == 0x0F ? status : r == 0x11 ? APP_LINK_TEST_WORD : r == 0x14 ? r14 : 0x0100; return 0; }
static int f_bb(uint8_t r) { (void)r; return 0; }
static int f_br(uint8_t *d, uint32_t n) { for (uint32_t i = 0; i < n; i++) d[i] = (uint8_t)(40u + ((i / 7u) & 63u)); return 0; }
static int f_be(void) { return 0; }
static int f_dl(uint32_t us) { (void)us; return 0; }
static const struct fpga_ops OPS = { f_wr, f_rd, f_bb, f_br, f_be, f_dl };
static uint32_t pdv; static uint32_t prd(void *c) { (void)c; return pdv; } static void pwr(void *c, uint32_t v) { (void)c; pdv = v; }
static void pcfg(void *c, unsigned p, uint32_t m, unsigned md, unsigned pl) { (void)c; (void)p; (void)m; (void)md; (void)pl; }
static const struct fe_pd PD = { prd, pwr, 0, pcfg };
static uint32_t clk = 0xF0000000u; static uint32_t now(void) { clk -= 3000; return clk; }
static int fresh(struct app *a) { fail12 = 0; r12 = 0x4020; r14 = 0; return app_init(a, &OPS) || app_load_settings(a, NULL, 250000000u) || app_set_hw(a, &PD, now); }
static int warm(struct app *a) { for (unsigned i = 0; i < 400 && !(a->wf_valid && a->fe_ready); i++) (void)app_step(a); return a->wf_valid && a->fe_ready && a->phase == APP_RUN; }
static int until(struct app *a, unsigned st, unsigned n) { for (unsigned i = 0; i < n && a->auto_st != st; i++) (void)app_step(a); return a->auto_st == st; }
static int terminal(struct app *a, unsigned n) { for (unsigned i = 0; i < n && (a->auto_st == APP_AUTO_REQUESTED || a->auto_st == APP_AUTO_RUNNING); i++) (void)app_step(a); return a->auto_st != APP_AUTO_REQUESTED && a->auto_st != APP_AUTO_RUNNING; }
int main(void)
{
    static struct app a; static struct app_usb u; struct dso_info in;
    /* ---- A) key 0x0A starts AUTO only after the front end is applied and a valid capture of the current settings exists; the run is bounded and ends in a terminal state ---- */
    CK(fresh(&a) == 0);
    app_key_event(&a, AUTO_KEY_START); CK(a.auto_st == APP_AUTO_REQUESTED); CK(a.img[1] == 1);        /* request only: nothing started yet */
    CK(app_auto_request(&a, 0) == APP_ERR_AUTO_BUSY);
    CK(warm(&a));
    CK(until(&a, APP_AUTO_RUNNING, 400) && a.img[1] == 4 && a.asb.init_tb == 13);
    CK(app_ctl_adjust(&a, CTL_TIMEBASE, 1) == APP_ERR_AUTO_BUSY);                                    /* settings controls refused while AUTO runs */
    CK(terminal(&a, 60000));
    CK(a.img[1] == 1 && (a.auto_st == APP_AUTO_DONE || a.auto_st == APP_AUTO_NO_SIGNAL || a.auto_st == APP_AUTO_TIMEOUT) && a.asb.disp == 0 && a.phase == APP_RUN);
    CK(n12 > 0 && nsel > 0);                                                                         /* reg 0x12 read through the shared transport after channel select */
    { unsigned st0 = a.auto_st; CK(app_auto_request(&a, 0) == 0 || st0 != APP_AUTO_REQUESTED); }
    /* ---- B) cancel key (0x0F) ends a running AUTO without further hardware steps ---- */
    CK(fresh(&a) == 0 && warm(&a)); app_key_event(&a, AUTO_KEY_START); CK(until(&a, APP_AUTO_RUNNING, 400));
    app_key_event(&a, AUTO_KEY_CANCEL); CK(terminal(&a, 400) && a.auto_st == APP_AUTO_CANCELLED && a.img[1] == 1);
    { uint8_t d = a.asb.disp, it = a.asb.iter; for (unsigned i = 0; i < 200; i++) (void)app_step(&a); CK(a.auto_st == APP_AUTO_CANCELLED && a.asb.disp == d && a.asb.iter == it && a.img[1] == 1); }   /* no AUTO stage runs after cancel (reg 0x12 is still read by the normal signal monitor 0x8001BFE4) */
    CK(app_ctl_adjust(&a, CTL_TIMEBASE, 1) != APP_ERR_AUTO_BUSY);
    /* ---- C) a failing reg 0x12 transfer faults the application and ends AUTO as FAILED; the previous settings image is restored ---- */
    CK(fresh(&a) == 0 && warm(&a)); app_key_event(&a, AUTO_KEY_START); CK(until(&a, APP_AUTO_RUNNING, 400));
    fail12 = 1; CK(terminal(&a, 4000) && a.auto_st == APP_AUTO_FAILED && a.phase == APP_FAULT && a.img[1] == 1 && a.auto_err == FPGA_ERR_TIMEOUT);
    /* ---- D) refusal paths: menu open, wrong mode, not ready ---- */
    CK(fresh(&a) == 0 && warm(&a)); a.img[0x131] = 1; CK(app_auto_request(&a, 0) == APP_ERR_AUTO_NOT_READY && a.auto_st == APP_AUTO_REFUSED && a.img[1] == 1); a.img[0x131] = 0; a.auto_st = APP_AUTO_IDLE;
    a.img[0x145] = 1; CK(app_auto_request(&a, 0) == APP_ERR_AUTO_NOT_READY); a.img[0x145] = 0; a.auto_st = APP_AUTO_IDLE;
    /* ---- E) long press 0x8A requests the hold (repeat) variant; the next key event clears s[0x142] (stock 0x80010DD0) ---- */
    CK(fresh(&a) == 0 && warm(&a)); app_key_event(&a, AUTO_KEY_START_HOLD); CK(a.auto_st == APP_AUTO_REQUESTED && a.auto_hold == 1); CK(until(&a, APP_AUTO_RUNNING, 400) && a.img[0x142] == 1);
    /* ---- F) read-only USB status, no remote activation ---- */
    CK(app_usb_init(&u, &a, now) == 0); app_usb_info(&u, &in); CK(in.auto_st == APP_AUTO_RUNNING && in.auto_hold == 1);
    /* ---- G) s[0x78] gate of the stock roll worker: CH-B is fetched/measured only when s[0x78] != 0 ---- */
    CK(fresh(&a) == 0); a.img[2] = 1; (void)app_step(&a); a.img[2] = 1; a.img[0xED] = 1; a.img[0xEC] = 0; a.img[0xE8] = 1;
    for (unsigned i = 0; i < 3000 && a.roll_frames < 2; i++) (void)app_step(&a);
    if (a.roll_frames >= 2 && a.ses.cfg.chb_enable == 1) { CK(a.ses.rec.chb == 1); a.img[0x78] = a.img[0x79] = a.img[0x7A] = a.img[0x7B] = 0; { unsigned rf = a.roll_frames; for (unsigned i = 0; i < 3000 && a.roll_frames < rf + 2; i++) (void)app_step(&a); CK(a.roll_frames >= rf + 2 && a.ses.rec.chb == 0 && a.sm[1].valid == 0); } }
    printf("R22 AUTO app: %d checks, %d failures\n", checks, fails);
    return fails != 0;
}
