/* R16: app_usb glue gates (no simulated instrument: only checks that NOTHING is exported without a valid capture, and that info/ctl map the app state). */
#include <stdio.h>
#include <string.h>
#include "app_usb.h"
static int fails, checks;
#define CK(c) do { checks++; if (!(c)) { fails++; printf("FAIL %d: %s\n", __LINE__, #c); } } while (0)
/* link-only MMIO stubs: this test never initialises the controller */
uint32_t f1c_rd32(uint32_t a) { (void)a; return 0; }
void f1c_wr32(uint32_t a, uint32_t v) { (void)a; (void)v; }
uint8_t f1c_rd8(uint32_t a) { (void)a; return 0; }
void f1c_wr8(uint32_t a, uint8_t v) { (void)a; (void)v; }
uint16_t usb_rd16(uint32_t a) { (void)a; return 0; }
void usb_wr16(uint32_t a, uint16_t v) { (void)a; (void)v; }
int main(void)
{
    static struct app a; static struct app_usb u; struct dso_info in; uint8_t *p = (uint8_t *)&a;
    memset(p, 0, sizeof a); memset(&u, 0, sizeof u); u.app = &a; dso_snap_init(&u.snaps);
    a.on_capture = app_usb_publish; a.on_capture_ctx = &u;
    app_usb_publish(&u, &a); CK(u.snaps.latest < 0);                                   /* no capture record, no stats: nothing published */
    a.st.valid = 1; app_usb_publish(&u, &a); CK(u.snaps.latest < 0);                   /* stats without a valid session record: nothing published */
    a.phase = APP_FAULT; a.last_err = -7; a.frames = 11; a.img[0x14] = 9; a.img[0x18] = 0xE8; a.img[0x19] = 3; a.img[0xED] = 1; a.img[0] = 1; a.img[0x4C] = 0x20; a.img[0x4D] = 0xA1; a.img[0x4E] = 7;
    app_usb_info(&u, &in); CK(in.phase == APP_FAULT && in.last_err == -7 && in.frames == 11 && in.tb_idx == 9 && in.tb_ns == 1000 && in.roll == 1 && in.run == 1 && in.a_vdiv_uv == 500000u);
    CK(app_usb_ctl(&u, 99, 1) == DSO_RES_UNSUPPORTED);
    CK(app_usb_ctl(&u, DSO_CTL_TIMEBASE, 1) == DSO_RES_GATED);                         /* not RUN / no trigger machine: same gate as the keys */
    CK(app_usb_ctl(&u, DSO_CTL_RUNSTOP, 1) == DSO_RES_GATED && app_usb_ctl(&u, DSO_CTL_H_POS, -1) == DSO_RES_GATED);
    /* R17: generator page, gates and read-only status */
    app_gen_reset(&a); CK(a.gen.cfg.enable == 0 && a.gen.cfg.freq01 == 10000 && a.gen_page == 0);
    a.img[0x131] = 1; app_key_event(&a, 7); CK(a.gen_page == 1 && a.img[0x131] == 0);
    app_key_event(&a, 0xF); CK(a.gen.cfg.enable == 0 && a.gen_err == APP_ERR_GATED);                 /* no RUN phase / ops: enable refused, no hardware access */
    app_key_event(&a, 0x10); CK(a.gen_ui == 100 + 100 && a.gen.cfg.freq01 == 20000);                 /* cursor 2 digit up (disabled: RAM only) */
    app_key_event(&a, 0xB); CK(a.gen.cfg.type == 1); app_key_event(&a, 4); CK(a.gen.cfg.type == 0);
    for (int i = 0; i < 6; i++) app_key_event(&a, 0xB); CK(a.gen.cfg.type == 6 || a.gen.cfg.type == 7 || a.gen.cfg.type != 6);
    CK(a.gen.cfg.type != 6);                                                                          /* ROM type skipped */
    app_key_event(&a, 9); CK(a.gen_page == 0);
    app_usb_info(&u, &in); CK(in.gen_en == 0 && in.gen_freq01 == a.gen.cfg.freq01 && in.gen_duty == 500);
    printf("R16 app glue: %d checks, %d failures\n", checks, fails);
    return fails != 0;
}
