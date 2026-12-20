/* V10-R10 host check: compares acq_timebase / acq_settings against vectors produced by running the STOCK routines in an ARM model (emu_diff_r10.py).
 * This is arithmetic/sequence equivalence only; no hardware, no simulated instrument. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "acq_settings.h"
#include "app.h"
static struct { uint8_t reg[64]; uint32_t val[64]; int n; } wl;
static int wr_(uint8_t r, uint32_t v) { if (wl.n < 64) { wl.reg[wl.n] = r; wl.val[wl.n] = v; } wl.n++; return 0; }
static const struct fpga_ops ops = { .reg_write = wr_ };
static unsigned fails, checks;
#define CHECK(c) do { checks++; if (!(c)) { fails++; if (fails < 20) printf("FAIL line %d: %s (vector %d)\n", __LINE__, #c, vec); } } while (0)
static int hex(const char *s, uint8_t *o, int n) { for (int i = 0; i < n; i++) { unsigned v; if (sscanf(s + 2 * i, "%2x", &v) != 1) return -1; o[i] = (uint8_t)v; } return 0; }
int main(int argc, char **argv)
{
    static char line[20000]; FILE *f = fopen(argc > 1 ? argv[1] : "tests/vectors/r10_vectors.txt", "r"); int vec = 0; unsigned nt = 0, nl = 0, nd = 0, na = 0;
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
    /* app path: stock default constants alone must NOT enter RUN (s[0xD0]==0, s[0xE4]==0 are derived by unreconstructed stock code) */
    {
        static struct app ap; static int reg11; (void)reg11; vec = -1;
        wl.n = 0; (void)app_init;
        memset(&ap, 0, sizeof ap); ap.phase = APP_NO_CONFIG; acq_session_init(&ap.ses, &ops, ap.bufA, APP_BUF, ap.bufB, APP_BUF);
        CHECK(app_load_settings(&ap, NULL, ACQ_TB_REG7_DEFAULT_CLOCK) == ACQ_TB_ERR_DIV0); CHECK(ap.phase == APP_NO_CONFIG); CHECK(ap.cfg_reason == ACQ_TB_ERR_DIV0);
        CHECK(app_step(&ap) == 0); CHECK(wl.n == 0);                      /* no hardware write in NO_CONFIG */
        uint8_t blob[ACQ_SET_BLOB]; memset(blob, 0, sizeof blob); blob[344] = 99;   /* valid marker, empty settings: rate 0 -> still unsupported */
        CHECK(app_load_settings(&ap, blob, ACQ_TB_REG7_DEFAULT_CLOCK) == ACQ_TB_ERR_DIV0); CHECK(ap.img_from_flash == 1 && ap.img[1] == 1 && ap.img[301] == 255 && ap.img[266] == 50);
        blob[344] = 98; CHECK(app_load_settings(&ap, blob, ACQ_TB_REG7_DEFAULT_CLOCK) != 0 && ap.img_from_flash == 0 && ap.img[20] == 0x10);   /* invalid marker -> defaults */
        /* logic-only configuration (arithmetic path check, NOT instrument data): rate 250 MHz/1000, float multiplier 4.0 (0x40800000), window 0..99 */
        blob[344] = 99; { uint32_t d = 250000u; blob[0xD0] = d & 255; blob[0xD1] = d >> 8 & 255; blob[0xD2] = d >> 16 & 255; }
        blob[0xE4] = 0; blob[0xE5] = 0; blob[0xE6] = 0x80; blob[0xE7] = 0x40; blob[0xE2] = 99;
        CHECK(app_load_settings(&ap, blob, ACQ_TB_REG7_DEFAULT_CLOCK) == 0); CHECK(ap.phase == APP_RUN); CHECK(wl.n == 0);
    }
    printf("R10 host: timebase %u, load %u, defaults %u, apply %u vectors; %u checks, %u failures\n", nt, nl, nd, na, checks, fails);
    return fails ? 1 : 0;
}
