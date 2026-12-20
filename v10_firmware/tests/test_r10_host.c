/* V10-R10 host check: compares acq_timebase / acq_settings against vectors produced by running the STOCK routines in an ARM model (emu_diff_r10.py).
 * This is arithmetic/sequence equivalence only; no hardware, no simulated instrument. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "acq_settings.h"
#include "app.h"
#include "acq_derive.h"
static struct { uint8_t reg[64]; uint32_t val[64]; int n; } wl;
static int wr_(uint8_t r, uint32_t v) { if (wl.n < 64) { wl.reg[wl.n] = r; wl.val[wl.n] = v; } wl.n++; return 0; }
static const struct fpga_ops ops = { .reg_write = wr_ };
static unsigned fails, checks;
#define CHECK(c) do { checks++; if (!(c)) { fails++; if (fails < 20) printf("FAIL line %d: %s (vector %d)\n", __LINE__, #c, vec); } } while (0)
static int hex(const char *s, uint8_t *o, int n) { for (int i = 0; i < n; i++) { unsigned v; if (sscanf(s + 2 * i, "%2x", &v) != 1) return -1; o[i] = (uint8_t)v; } return 0; }
int main(int argc, char **argv)
{
    static char line[20000]; FILE *f = fopen(argc > 1 ? argv[1] : "tests/vectors/r10_vectors.txt", "r"); int vec = 0; unsigned nt = 0, nl = 0, nd = 0, na = 0, nd2 = 0, nfault = 0, ndiv0 = 0, nc = 0;
    if (!f) { puts("no vectors"); return 2; }
    while (fgets(line, sizeof line, f)) {
        vec++;
        if (!strncmp(line, "TBASE", 5)) {
            unsigned long W, D, chb, w; uint32_t got; sscanf(line + 6, "%lu %lu %lu %lu", &W, &D, &chb, &w); nt++;
            CHECK(acq_timebase_word((uint32_t)W, (uint32_t)D, (uint8_t)chb, &got) == 0 && got == (uint32_t)w);
        } else if (!strncmp(line, "LOAD", 4)) {
            uint8_t blob[ACQ_SET_BLOB], pre[ACQ_SET_IMG], post[ACQ_SET_IMG]; char *p = line + 5; int ret; nl++;
            hex(p, blob, ACQ_SET_BLOB); p += 2 * ACQ_SET_BLOB + 1; hex(p, pre, ACQ_SET_IMG); p += 2 * ACQ_SET_IMG + 1; ret = atoi(p); p = strchr(p, ' ') + 1; hex(p, post, ACQ_SET_IMG);
            uint8_t img[ACQ_SET_IMG]; memcpy(img, pre, sizeof img);
            CHECK(acq_settings_load(img, blob) == ret); CHECK(!memcmp(img, post, sizeof img));
        } else if (!strncmp(line, "DEFAULTS", 8)) {
            uint8_t pre[ACQ_SET_IMG], post[ACQ_SET_IMG]; char *p = line + 9; nd++;
            hex(p, pre, ACQ_SET_IMG); p += 2 * ACQ_SET_IMG + 1; hex(p, post, ACQ_SET_IMG); acq_settings_defaults(pre); CHECK(!memcmp(pre, post, sizeof pre));
        } else if (!strncmp(line, "CHAIN", 5)) {
            uint8_t pre[ACQ_SET_IMG], post[ACQ_SET_IMG]; char *p = line + 6; unsigned long a8, a12, a16, a20; int st; nc++;
            hex(p, pre, ACQ_SET_IMG); p += 2 * ACQ_SET_IMG + 1; st = atoi(p); p = strchr(p, ' ') + 1; hex(p, post, ACQ_SET_IMG); p += 2 * ACQ_SET_IMG + 1; sscanf(p, "%lu %lu %lu %lu", &a8, &a12, &a16, &a20);
            struct acq_derive_ram ram = ACQ_RAM_INIT; struct acq_derive_notes nt; uint8_t img[ACQ_SET_IMG]; memcpy(img, pre, sizeof img);
            int rc = acq_settings_refresh(img, &ram, &nt); CHECK(st == 0 && (rc == 0 || rc == ACQ_DV_ERR_DIV0));
            { int same = !memcmp(img, post, sizeof img); CHECK(same); if (!same && getenv("DBG")) for (unsigned i = 0; i < ACQ_SET_IMG; i++) if (img[i] != post[i]) { printf("  chain vec %d off 0x%X got %02X want %02X\n", vec, i, img[i], post[i]); break; } }
            CHECK(ram.w8 == a8 && ram.w12 == a12 && ram.w16 == a16 && ram.w20 == a20);
        } else if (!strncmp(line, "DERIVE", 6)) {
            uint8_t pre[ACQ_SET_IMG], post[ACQ_SET_IMG]; unsigned long clk, w8, w12, w16, w20; int st, popup; char *p = line + 7, *q; unsigned long r8_, r12_, r16_, r20_;
            hex(p, pre, ACQ_SET_IMG); p += 2 * ACQ_SET_IMG + 1; sscanf(p, "%lu %lu %lu %lu %lu %d %d", &clk, &w8, &w12, &w16, &w20, &st, &popup);
            q = p; for (int i = 0; i < 7; i++) q = strchr(q, ' ') + 1;
            nd2++; struct acq_derive_ram ram = { (uint32_t)clk, (uint32_t)w8, (uint32_t)w12, (uint32_t)w16, (uint32_t)w20 }; struct acq_derive_notes nt; uint8_t img[ACQ_SET_IMG];
            memcpy(img, pre, sizeof img); int rc = acq_derive(img, &ram, &nt);
            if (st) { CHECK(rc != 0); nfault++; }
            else {
                hex(q, post, ACQ_SET_IMG); q = strchr(q, ' ') + 1; sscanf(q, "%lu %lu %lu %lu", &r8_, &r12_, &r16_, &r20_);
                CHECK(rc == 0 || rc == ACQ_DV_ERR_DIV0); if (rc) ndiv0++;
                {
                    int same = !memcmp(img, post, sizeof img); CHECK(same);
                    if (!same && getenv("DBG") && fails < 40) { static const unsigned o[] = {0,2,0x14,0xD0,0xEF,0xF4,8,0x10,0xF0,0xED,0xD8,0xDC,0xE4,0xE0,0xE2,0x30,0x38,0x48,0x18}; printf("  v%d", vec); for (unsigned i = 0; i < sizeof o/sizeof o[0]; i++) { unsigned a = 0, b = 0; for (int k = 3; k >= 0; k--) { a = a << 8 | img[o[i]+k]; b = b << 8 | post[o[i]+k]; } if (o[i]<3) { a &= 255; b &= 255; } printf(" [%X]%X/%X", o[i], a, b); } printf("\n"); }
                    if (!same && fails < 12) for (unsigned i = 0; i < ACQ_SET_IMG; i++) if (img[i] != post[i]) { printf("  vec %d off 0x%X got %02X want %02X\n", vec, i, img[i], post[i]); break; }
                    CHECK(ram.w8 == r8_ && ram.w12 == r12_ && ram.w16 == r16_ && ram.w20 == r20_); CHECK(nt.limit_popup == popup);
                }
            }
        } else if (!strncmp(line, "APPLY", 5)) {
            unsigned long W, D, chb, ed, f157, sh0, wa, wb, en, b16; long lv; int n; char *p = line + 6; na++;
            int used = 0; sscanf(p, "%lu %lu %lu %lu %lu %lu %lu %lu %lu %lu %ld %d%n", &W, &D, &chb, &ed, &f157, &sh0, &wa, &wb, &en, &b16, &lv, &n, &used); p += used;
            struct acq_settings s; memset(&s, 0, sizeof s); struct acq_hw_shadow sh = { (uint8_t)sh0, 0, 0 };
            s.cfg.chb_enable = (uint8_t)chb; s.cfg.flag_ed = (uint8_t)ed; s.cfg.flag_157 = (uint8_t)f157; s.cfg.win_a = (uint32_t)wa; s.cfg.win_b = (uint32_t)wb;
            s.trig_en = (uint8_t)en; s.trig_b16 = (uint8_t)b16; s.trig_level = (int16_t)lv; s.rate_d = (uint32_t)D; wl.n = 0;
            CHECK(acq_apply_config(&ops, &sh, &s, (uint32_t)W) == 0); CHECK(wl.n == n);
            for (int i = 0; i < n && i < 64; i++) { unsigned r, v; int u = 0; sscanf(p, "%u %u%n", &r, &v, &u); p += u; CHECK(wl.reg[i] == r && wl.val[i] == v); }
        }
    }
    /* app path (R11): stock default constants now derive a complete configuration */
    {
        static struct app ap; vec = -1;
        wl.n = 0; memset(&ap, 0, sizeof ap); ap.phase = APP_NO_CONFIG; acq_session_init(&ap.ses, &ops, ap.bufA, APP_BUF, ap.bufB, APP_BUF);
        CHECK(app_load_settings(&ap, NULL, ACQ_TB_REG7_DEFAULT_CLOCK) == 0); CHECK(ap.phase == APP_RUN && ap.cfg_reason == 0 && wl.n == 0);
        CHECK(ap.set.rate_d == 12500000u && ap.set.cfg.win_first == 0 && ap.set.cfg.win_last == 299 && ap.set.cfg.mult_bits == 0x42C80000u && ap.set.cfg.trig_wrap == 0x10000u);
        uint8_t blob[ACQ_SET_BLOB]; memset(blob, 0, sizeof blob); blob[344] = 99;   /* valid marker, all-zero settings -> zero divisor / zero float: must NOT become RUN */
        CHECK(app_load_settings(&ap, blob, ACQ_TB_REG7_DEFAULT_CLOCK) != 0 && ap.phase == APP_NO_CONFIG && ap.img_from_flash == 1 && ap.img[1] == 1 && ap.img[266] == 50);
        blob[344] = 98; CHECK(app_load_settings(&ap, blob, ACQ_TB_REG7_DEFAULT_CLOCK) == 0 && ap.img_from_flash == 0 && ap.phase == APP_RUN);   /* invalid marker -> defaults */
    }
    printf("R10/R11 host: timebase %u, load %u, defaults %u, apply %u, derive %u (div0-flagged %u), chain %u vectors; %u checks, %u failures\n", nt, nl, nd, na, nd2, ndiv0, nc, checks, fails);
    return fails ? 1 : 0;
}
