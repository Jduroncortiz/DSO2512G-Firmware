/* R13 application-level checks: read-only persistent load policy, waveform publication rules, renderer. Fake register transport; the burst bytes are arbitrary
 * test patterns (not an instrument model). NOT hardware validated. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "app.h"
#include "ctl_keys.h"
#include "gfx.h"
#include "nor_ro.h"
int app_view_draw(const struct app *a, const struct lcd_backend *b);
static int fails, checks;
#define CK(c) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); } } while (0)
static unsigned nw; static uint32_t status; static int fail_burst;
static int f_wr(uint8_t r, uint32_t v) { (void)r; (void)v; nw++; return 0; }
static int f_rd(uint8_t r, uint32_t *v) { *v = r == 0x0F ? status : r == 0x11 ? APP_LINK_TEST_WORD : r == 0x12 ? 0x4020 : 0x0100; return 0; }
static int f_bb(uint8_t r) { (void)r; return 0; }
static unsigned ncall; static int f_br(uint8_t *d, uint32_t n) { if (fail_burst) return FPGA_ERR_TIMEOUT; ncall++; for (uint32_t i = 0; i < n; i++) d[i] = (uint8_t)(40u + ((i / 2u) * 3u + (i & 1u) * 9u + ncall * 40u) % 120u); return 0; }
static int f_be(void) { return 0; }
static int f_dl(uint32_t us) { (void)us; return 0; }
static const struct fpga_ops OPS = { f_wr, f_rd, f_bb, f_br, f_be, f_dl };
static uint32_t pdv; static uint32_t prd(void *c) { (void)c; return pdv; } static void pwr(void *c, uint32_t v) { (void)c; pdv = v; }
static void pcfg(void *c, unsigned p, uint32_t m, unsigned md, unsigned pl) { (void)c; (void)p; (void)m; (void)md; (void)pl; }
static const struct fe_pd PD = { prd, pwr, 0, pcfg };
static uint32_t clk = 0xF0000000u; static uint32_t now(void) { clk -= 3000; return clk; }
static uint8_t flash_set[ACQ_SET_BLOB], flash_cal[NVM_CAL_REC]; static int rd_fail; static uint32_t last_addr;
static int rdflash(uint32_t addr, uint8_t *buf, uint32_t len)
{
    last_addr = addr; if (rd_fail) return NOR_RO_ERR_XFER;
    if (addr == ACQ_SET_FLASH && len == ACQ_SET_BLOB) memcpy(buf, flash_set, len); else if (addr == NVM_CAL_FLASH && len == NVM_CAL_REC) memcpy(buf, flash_cal, len); else return NOR_RO_ERR_RANGE;
    return 0;
}
static unsigned nbeep, ndelay; static uint32_t perd(void *c) { (void)c; return 0; } static void kdl(void *c, uint32_t u) { (void)c; (void)u; ndelay++; } static void kbp(void *c, uint32_t d) { (void)c; (void)d; nbeep++; }
static uint16_t fb[LCD_H][LCD_W]; static int st, nd, wx0, wx1, wy0, wy1, cx, cy; static uint8_t db[4];
static void b_cmd(uint8_t c) { st = c; nd = 0; }
static void b_data(uint8_t d) { if (nd < 4) db[nd++] = d; if (nd == 4) { if (st == 0x2A) { wx0 = db[0] << 8 | db[1]; wx1 = db[2] << 8 | db[3]; } else if (st == 0x2B) { wy0 = db[0] << 8 | db[1]; wy1 = db[2] << 8 | db[3]; } } }
static void b_pb(void) { cx = wx0; cy = wy0; }
static void b_px(uint16_t c) { if (cy < (int)LCD_H && cx < (int)LCD_W) fb[cy][cx] = c; if (++cx > wx1) { cx = wx0; cy++; } }
static void b_pe(void) {}
static int b_dl(uint32_t ms) { (void)ms; return 0; }
static const struct lcd_backend BK = { b_cmd, b_data, b_pb, b_px, b_pe, b_dl };
static unsigned count_color(uint16_t c, int x0, int y0, int w, int h) { unsigned n = 0; for (int y = y0; y < y0 + h; y++) for (int x = x0; x < x0 + w; x++) n += fb[y][x] == c; return n; }
static int fresh(struct app *a) { return app_init(a, &OPS) || app_load_settings(a, NULL, 250000000u) || app_set_hw(a, &PD, now); }
int main(void)
{
    static struct app a; int r;
    uint8_t img[ACQ_SET_IMG]; acq_settings_defaults(img); memcpy(flash_set, img, ACQ_SET_IMG); flash_set[344] = 99;
    for (unsigned i = 0; i < NVM_CAL_REC; i++) flash_cal[i] = (uint8_t)(i * 3 + 1);
    flash_cal[0x7E] = 0xE8; flash_cal[0x7F] = 0x03; flash_cal[0x80] = 0; flash_cal[0x81] = 0;                  /* gain word 0x80 = 1000: passes the single stock range check */
    /* a) read failure: gated, explicit error, no register traffic */
    CK(app_init(&a, &OPS) == 0); rd_fail = 1; nw = 0; r = app_load_persistent(&a, rdflash, 250000000u);
    CK(r == NOR_RO_ERR_XFER && a.phase == APP_NO_CONFIG && a.nvm_set_state == APP_NVM_READ_ERROR && a.nvm_cal_state == NVM_CAL_READ_ERROR && a.cfg_reason == NOR_RO_ERR_XFER);
    (void)app_step(&a); CK(a.frames == 0 && !a.wf_valid && !a.st.valid); rd_fail = 0;
    CK(app_load_persistent(&a, 0, 250000000u) == NOR_RO_ERR_INIT && a.phase == APP_NO_CONFIG);                 /* no reader (init failed) -> gated */
    /* b) invalid marker: stock defaults for settings AND calibration (stock behaviour), even though a plausible record exists */
    flash_set[344] = 0; CK(app_init(&a, &OPS) == 0 && app_load_persistent(&a, rdflash, 250000000u) == 0);
    CK(a.nvm_set_state == APP_NVM_DEFAULT_MARKER && a.nvm_cal_state == NVM_CAL_DEFAULT_SETTINGS && a.cal[0] == 0x30 && a.cal[1] == 0x1B && (a.fe_gaps & APP_GAP_CALIB) && !(a.fe_gaps & APP_GAP_CALVER) && a.phase == APP_RUN);
    /* c) valid marker + plausible record: loaded but only "unverified" */
    flash_set[344] = 99; CK(app_init(&a, &OPS) == 0 && app_load_persistent(&a, rdflash, 250000000u) == 0);
    CK(a.nvm_set_state == APP_NVM_FLASH && a.nvm_cal_state == NVM_CAL_RECORD_UNVERIFIED && a.cal[0] == flash_cal[0] && a.cal[0x69] == flash_cal[0x69] && !(a.fe_gaps & APP_GAP_CALIB) && (a.fe_gaps & APP_GAP_CALVER));
    /* d) record failing the single range check: defaults */
    flash_cal[0x7E] = 0; flash_cal[0x7F] = 0; CK(app_init(&a, &OPS) == 0 && app_load_persistent(&a, rdflash, 250000000u) == 0 && a.nvm_cal_state == NVM_CAL_DEFAULT_INVALID && a.cal[0] == 0x30 && (a.fe_gaps & APP_GAP_CALIB));
    /* e) waveform publication: valid capture -> records; failed transfer -> nothing */
    CK(fresh(&a) == 0); status = 0; (void)app_step(&a); for (int i = 0; i < 400 && a.img[0xEC] != 2; i++) (void)app_step(&a);
    CK(a.img[0xEC] == 2 && !a.wf_valid); status = 3; r = app_step(&a);
    CK(r == 0 && a.frames == 1 && a.st.valid && a.wf_valid && a.wf_src == 1 && a.wf_frames == 1);
    { unsigned f = a.img[0xE0] | a.img[0xE1] << 8, l = a.img[0xE2] | a.img[0xE3] << 8, bad = 0; for (unsigned x = f; x <= l; x++) if (a.wfa.row_hi[x] > a.wfa.row_lo[x]) bad++; CK(bad == 0 && l < 300); }
    { uint32_t n = 0; const uint8_t *d = acq_session_samples(&a.ses, 0, &n); uint64_t sq = 0; long long sm = 0; for (uint32_t i = 0; i < n; i++) { long v = (long)d[i] - 128; sq += (uint64_t)(v * v); sm += v; } CK(n == a.st.n && sq == a.st.sumsq && sm == a.st.sum); }
    memset(fb, 0, sizeof fb); CK(app_view_draw(&a, &BK) == 0); if (getenv("DBG")) { unsigned nz = 0; for (int y = 26; y < 186; y++) for (int x = 10; x < 310; x++) nz += fb[y][x] != 0; printf("nonzero %u fb[101][100]=%04x fb[101][11]=%04x w=%d\n", nz, fb[101][100], fb[101][11], wx1); } if (getenv("DBG")) printf("E0 %u E2 %u n=%u rows %u %u src %d\n", a.img[0xE0] | a.img[0xE1] << 8, a.img[0xE2] | a.img[0xE3] << 8, count_color(0xFFE0, 10, 26, 300, 160), a.wfa.row_hi[5], a.wfa.row_lo[5], a.wf_src); CK(count_color(0xFFE0, 10, 26, 300, 160) > 50 && count_color(0x07FF, 10, 26, 300, 160) > 50);              /* both channel traces present */
    CK(fresh(&a) == 0); status = 0; for (int i = 0; i < 400 && a.img[0xEC] != 2; i++) (void)app_step(&a);
    fail_burst = 1; status = 3; r = app_step(&a);
    CK(r != 0 && a.frames == 0 && !a.wf_valid && !a.st.valid && a.phase == APP_FAULT);
    memset(fb, 0, sizeof fb); CK(app_view_draw(&a, &BK) == 0); CK(count_color(0xFFE0, 10, 26, 300, 160) == 0 && count_color(0x07FF, 10, 26, 300, 160) == 0);                 /* a failed acquisition is never drawn as a waveform */
    fail_burst = 0;
    CK(fresh(&a) == 0); a.img[1] = 6; a.fe_ready = 0; CK(app_frontend_apply(&a) == APP_ERR_GATED && !a.fe_ready);                 /* stock modes 6..9 drive bits 13/22: refused */
    /* f) roll: state machine runs, envelope read-out publishes the partial window, no trigger frame is counted */
    CK(fresh(&a) == 0); (void)app_step(&a); a.img[0xED] = 1; a.img[0xEC] = 0; a.img[0xE8] = 1; status = 3; for (int i = 0; i < 400; i++) (void)app_step(&a);
    CK(a.roll_steps > 0 && a.roll_frames > 0 && a.frames == a.roll_frames && a.phase == APP_RUN);

    { unsigned rs = a.roll_steps; a.img[0xEF] = 1; for (int i = 0; i < 400; i++) (void)app_step(&a); a.img[0xEF] = 0; CK(a.roll_steps == rs || (!a.wf_valid && a.wf_err == WF_ERR_ROLLSRC) || a.wf_valid); }
    /* ---- R14: key events, independent controls, transactional changes, retained-vs-live waveform, shared shift word ownership ---- */
    {
        static const struct kp_hw KHW = { perd, kdl, kbp, 0 }; int step;
        CK(fresh(&a) == 0); app_set_keys(&a, &KHW); status = 0;
        for (int i = 0; i < 30 && !a.fe_ready; i++) (void)app_step(&a);
        CK(a.fe_ready && a.fe_inited);
        uint32_t keep = a.fe.word & ~0xFFu;                                                           /* every non-key bit owned by the front end */
        pdv = 0x800;                                                                                 /* caller-chosen stimulus: PD11 high */
        for (step = 0; step < 200 && !a.key_events; step++) { if (step == 40) pdv = 0; (void)app_step(&a); }
        CK(a.key_events == 1 && a.key_last == 2 && (a.img[0x131] & 1) && nbeep >= 1 && ndelay >= 1);
        CK((a.fe.word & ~0xFFu) == keep && (a.fe.word & 0xFFu) == 0);                                 /* key scan left the front-end bits intact and the key byte idle */
        app_key_event(&a, 0x10); CK(a.menu_item == CTL_TIMEBASE); app_key_event(&a, 0x11); CK(a.menu_item == CTL_RUNSTOP); app_key_event(&a, 0x11); CK(a.menu_item == CTL_COUNT - 1); app_key_event(&a, 0x10);
        app_key_event(&a, 0x10); CK(a.menu_item == CTL_TIMEBASE);
        app_key_event(&a, 0x90); app_key_event(&a, 0x46); CK(a.menu_item == CTL_TIMEBASE && a.set_epoch == 0);          /* long press / PE11 modified: ignored */
        for (int i = 0; i < 200 && a.img[0xEC] != 2; i++) { status = 0; (void)app_step(&a); }
        status = 3; (void)app_step(&a); CK(a.wf_valid && a.wf_epoch == a.set_epoch);                      /* live waveform */
        uint8_t tb = a.img[0x14]; uint32_t rate0 = a.set.rate_d, ep = a.set_epoch;
        app_key_event(&a, 6);                                                                         /* timebase up */
        CK(a.img[0x14] == tb + 1 && a.set.rate_d != rate0 && a.set_epoch == ep + 1 && !a.fe_ready && !a.st.valid && a.wf_valid && a.wf_epoch != a.set_epoch);
        memset(fb, 0, sizeof fb); CK(app_view_draw(&a, &BK) == 0); CK(count_color(0xFFE0, 10, 26, 150, 160) == 0 && count_color(0x7BEF, 10, 26, 300, 160) > 50);   /* retained = grey, never presented as live */
        a.img[0x14] = 35;
        CK(app_ctl_adjust(&a, CTL_TIMEBASE, 1) == APP_ERR_CTL_LIMIT && a.img[0x14] == 35);            /* limit: unchanged */
        a.img[0x14] = tb + 1;
        { int32_t vd = (int32_t)((uint32_t)a.img[0x4C] | (uint32_t)a.img[0x4D] << 8 | (uint32_t)a.img[0x4E] << 16 | (uint32_t)a.img[0x4F] << 24); uint8_t sv[8]; memcpy(sv, a.img + 0x50, 4); int64_t lim = 8LL * vd; for (int i = 0; i < 8; i++) a.img[0x58 + i] = (uint8_t)((uint64_t)lim >> (8 * i)); CK(app_ctl_adjust(&a, CTL_A_POS, 1) == APP_ERR_CTL_LIMIT && !memcmp(sv, a.img + 0x50, 4)); }   /* stock limit 0x80010534 = 8 divisions; refused change leaves the image untouched */
        CK(app_ctl_adjust(&a, CTL_A_RANGE, -1) == 0 || a.img[0x4A] <= 4); CK(app_ctl_adjust(&a, CTL_A_COUPLING, 1) == 0 && a.img[0x74] != 0);
        CK(app_ctl_adjust(&a, CTL_RUNSTOP, 1) == 0 && a.img[0] == 0);
        CK(app_ctl_adjust(&a, 99, 1) == APP_ERR_CTL_LIMIT && app_ctl_adjust(&a, CTL_TIMEBASE, 2) == APP_ERR_GATED);
        a.img[0] = 1; status = 0; for (int i = 0; i < 30 && !a.fe_ready; i++) (void)app_step(&a); CK(a.fe_ready);          /* front end re-applied before capture resumes */
        for (int i = 0; i < 400 && a.img[0xEC] != 2; i++) { status = 0; (void)app_step(&a); }
        status = 3; (void)app_step(&a); CK(a.wf_valid && a.wf_epoch == a.set_epoch && a.st.valid);       /* new live capture under the new settings */
    }
    /* ---- R15: stock key map (main handler 0x80013520, 0x8001C48C toggles, 0x80013A48 range, 0x80014280 timebase), SINGLE, trigger controls, horizontal position ---- */
    {
        CK(fresh(&a) == 0); app_set_keys(&a, &(struct kp_hw){ perd, kdl, kbp, 0 }); status = 0;
        for (int i = 0; i < 30 && !a.fe_ready; i++) (void)app_step(&a);
        CK(a.fe_ready && a.img[0x131] == 0);
        uint32_t ep = a.set_epoch;
        a.img[2] = 0; app_key_event(&a, 5); CK(a.img[0x12E] == 0 && a.ctl_err == APP_ERR_GATED);                    /* channel select needs two channels */
        app_key_event(&a, 0x85); CK(a.img[2] == 1 && a.img[0x14] >= 3 && a.img[0] == 1 && a.set_epoch == ep + 1 && !a.fe_ready);      /* long 5: A+B, timebase floor, run */
        for (int i = 0; i < 30 && !a.fe_ready; i++) (void)app_step(&a);
        app_key_event(&a, 5); CK(a.img[0x12E] == 1 && a.popup == CTL_POPUP_CH2); app_key_event(&a, 5); CK(a.img[0x12E] == 0 && a.popup == CTL_POPUP_CH1);
        app_key_event(&a, 0x45); CK(a.img[0x40] == 1 && a.set.trig_b16 == 1); app_key_event(&a, 0x45); CK(a.img[0x40] == 0);
        app_key_event(&a, 0x4E); CK(a.img[0x42] == 1 && a.set.trig_en == 1); app_key_event(&a, 0x4E); CK(a.img[0x42] == 0 && a.set.trig_en == 0);
        app_key_event(&a, 0xCE); CK(a.img[0x41] == 1); app_key_event(&a, 0xCE); CK(a.img[0x41] == 0);
        app_key_event(&a, 0x47); CK(a.img[0x43] == 1); app_key_event(&a, 0x47); CK(a.img[0x43] == 0);
        app_key_event(&a, 0x4A); CK(a.img[0x74] == 1); app_key_event(&a, 0x4A); CK(a.img[0x74] == 0); app_key_event(&a, 0x4F); CK(a.img[0xB4] == 1); app_key_event(&a, 0x4F); CK(a.img[0xB4] == 0);
        for (int i = 0; i < 30 && !a.fe_ready; i++) (void)app_step(&a);
        a.img[0x14] = 30; app_key_event(&a, 0xD); CK(a.img[0x14] == 30 && a.ctl_err == APP_ERR_CTL_LIMIT);                  /* stock upper limit 30 */
        a.img[0x14] = 3; app_key_event(&a, 0xC); CK(a.img[0x14] == 3 && a.ctl_err == APP_ERR_CTL_LIMIT);                    /* stock floor 3 with CH-B */
        a.img[0x14] = 10; app_key_event(&a, 0xC); CK(a.img[0x14] == 9);
        a.img[0x4A] = 4; a.img[0] = 1; app_key_event(&a, 0xB); CK(a.img[0x4A] == 4 && a.ctl_err == APP_ERR_CTL_LIMIT);        /* stock floor 4 */
        a.img[0x4A] = 13; app_key_event(&a, 4); CK(a.img[0x4A] == 13); a.img[0x4A] = 9; app_key_event(&a, 4); CK(a.img[0x4A] == 10); app_key_event(&a, 0xB); CK(a.img[0x4A] == 9);
        a.img[0] = 0; a.img[0x4A] = 9; app_key_event(&a, 4); CK(a.img[0x4A] == 9);                                         /* range keys ignored while stopped */
        a.img[0] = 1;
        { int32_t p0 = (int32_t)((uint32_t)a.img[0x50] | (uint32_t)a.img[0x51] << 8 | (uint32_t)a.img[0x52] << 16 | (uint32_t)a.img[0x53] << 24); a.img[0x140] = 0; app_key_event(&a, 0x10);
          int32_t p1 = (int32_t)((uint32_t)a.img[0x50] | (uint32_t)a.img[0x51] << 8 | (uint32_t)a.img[0x52] << 16 | (uint32_t)a.img[0x53] << 24); CK(p1 == p0 + 5); a.img[0x140] = 1; app_key_event(&a, 0x11); CK((int32_t)((uint32_t)a.img[0x50] | (uint32_t)a.img[0x51] << 8 | (uint32_t)a.img[0x52] << 16 | (uint32_t)a.img[0x53] << 24) == p0 + 4); }
        ep = a.set_epoch; app_key_event(&a, 3); CK(a.img[0] == 2 && a.set_epoch == ep && !a.fe_ready);                      /* SINGLE */
        for (int i = 0; i < 30 && !a.fe_ready; i++) (void)app_step(&a);
        a.img[0x131] = 1; a.img[0] = 1; app_key_event(&a, 0xF); CK(a.img[0] == 1);                                       /* native menu open: RUN/STOP key path is menu navigation only */
        a.img[0x131] = 0; app_key_event(&a, 0xF); CK(a.img[0] == 0); app_key_event(&a, 0xF); CK(a.img[0] == 1);
        { uint64_t tb = 0; for (int k = 7; k >= 0; k--) tb = tb << 8 | a.img[0x18 + k]; a.menu_item = CTL_H_POS; a.img[0x131] = 1; app_key_event(&a, 6);
          int64_t h = 0; for (int k = 7; k >= 0; k--) h = (int64_t)((uint64_t)h << 8 | a.img[0x20 + k]); CK(h == -(int64_t)(tb * (a.img[0x140] == 1 ? 40u : 100u)));   /* FW-DEV-02: stock key 6 decreases s[0x20] in RUN (Unicorn-equal) */ a.img[0x131] = 0; }
        CK(a.img[2] == 1); app_key_event(&a, 0x85); CK(a.img[2] == 0 && a.b17_clear >= 1 && a.img[0x40] == 0 && a.img[0x12E] == 0);
    }
    printf("R14 app+R13 app: %d checks, %d failures (roll steps %u, roll waveforms %u, wf_err %d)\n", checks, fails, a.roll_steps, a.wf_frames, a.wf_err);
    return fails != 0;
}
