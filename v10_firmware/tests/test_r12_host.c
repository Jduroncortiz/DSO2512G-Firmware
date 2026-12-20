/* R12 host test: front-end arithmetic vs vectors produced by executing the stock routines in the ARM model (tests/emu_diff_r12.py). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "frontend.h"
static uint32_t evk[256], evv[256]; static unsigned nev; static uint32_t pdcur;
static uint32_t prd2(void *c) { (void)c; return pdcur; }
static void pwr2(void *c, uint32_t v) { (void)c; if (nev < 256) { evk[nev] = 0; evv[nev] = v; nev++; } pdcur = v; }
static int rw2(uint8_t r, uint32_t v) { if (nev < 256) { evk[nev] = 0x100u + r; evv[nev] = v; nev++; } return 0; }
static void cfg2(void *c, unsigned port, uint32_t mask, unsigned mode, unsigned pull) { (void)c; if (nev < 256) { evk[nev] = 0x1000u + port; evv[nev] = mask; nev++; evk[nev] = 0x2000u + mode * 16u + pull; evv[nev] = 0; nev++; } }
static int rd2(uint8_t r, uint32_t *v) { (void)r; *v = 0; return 0; }
static int fails, checks;
#define CK(c) do { checks++; if (!(c)) { fails++; if (fails < 12) printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); } } while (0)
static unsigned hex(const char *p, uint8_t *o, unsigned n) { for (unsigned i = 0; i < n; i++) { unsigned v; sscanf(p + 2 * i, "%2x", &v); o[i] = (uint8_t)v; } return n; }
static uint32_t pdlog[64]; static unsigned npd; static uint32_t pdinit;
static uint32_t prd(void *c) { (void)c; return pdinit; }
static void pwr(void *c, uint32_t v) { (void)c; if (npd < 64) pdlog[npd] = v; npd++; }
int main(int argc, char **argv)
{
    { uint8_t cal[FE_CAL_SIZE], ref[FE_CAL_SIZE]; FILE *cf = fopen("tests/vectors/cal_default_model.bin", "rb"); fe_cal_defaults(cal); CK(cf && fread(ref, 1, sizeof ref, cf) == sizeof ref && !memcmp(cal, ref, sizeof ref)); if (cf) fclose(cf); }
    FILE *f = fopen(argc > 1 ? argv[1] : "tests/vectors/r12_vectors.txt", "r"); static char line[4096]; unsigned n[8] = {0};
    if (!f) { puts("no vectors"); return 2; }
    while (fgets(line, sizeof line, f)) {
        long long a, b, c, d, e; char *p;
        if (!strncmp(line, "GAIN", 4)) { uint8_t f1, f2, f3; sscanf(line + 5, "%lld %lld %lld %lld", &a, &b, &c, &d); fe_gain_flags((int32_t)a, &f1, &f2, &f3); CK(f1 == b && f2 == c && f3 == d); n[0]++; }
        else if (!strncmp(line, "PACK", 4)) { sscanf(line + 5, "%lld %lld %lld %lld %lld", &a, &b, &c, &d, &e); uint32_t r = a ? fe_pack_b((uint32_t)b, (uint32_t)c, (uint32_t)d) : fe_pack_a((uint32_t)b, (uint32_t)c, (uint32_t)d); CK(r == (uint32_t)e); n[1]++; }
        else if (!strncmp(line, "SHIFT", 5)) { struct fe_pd pd = { prd, pwr, 0 }; int pos; sscanf(line + 6, "%lld %lld %lld%n", &a, &b, &c, &pos); pdinit = (uint32_t)b; npd = 0; fe_shift_out(&pd, (uint32_t)a);
            CK(npd == (unsigned)c); p = line + 6 + pos; for (unsigned i = 0; i < npd && i < 64; i++) { long long v = strtoll(p, &p, 10); CK(pdlog[i] == (uint32_t)v); } n[2]++; }
        else if (!strncmp(line, "B16", 3)) { sscanf(line + 4, "%lld %lld %lld", &a, &b, &c); CK(fe_set_b16((uint32_t)a, (int)b) == (uint32_t)c); n[3]++; }
        else if (!strncmp(line, "OFFS", 4)) { uint8_t img[0x159], cal[0x90]; int ch = line[5] - '0'; uint32_t o; hex(line + 7, img, 0x159); hex(line + 7 + 0x159 * 2 + 1, cal, 0x90);
            sscanf(line + 7 + 0x159 * 2 + 1 + 0x90 * 2, "%lld %lld", &a, &b); int r = fe_offset_value(img, cal, ch, &o); CK(r == 0 && o == (uint32_t)(ch ? b : a));
            /* the stock call is 0x8000F9BC(this channel's value, shadow of the other); verified through DAC vectors */ n[4]++; (void)b; }
        else if (!strncmp(line, "APPLY", 5)) { uint8_t img[0x159], cal[0x90]; int ch = line[6] - '0'; struct fe_state st; struct fe_pd pd = { prd2, pwr2, 0, 0 }; struct fpga_ops o; memset(&o, 0, sizeof o); o.reg_write = rw2; o.reg_read = rd2;
            hex(line + 8, img, 0x159); hex(line + 8 + 0x159 * 2 + 1, cal, 0x90); p = line + 8 + 0x159 * 2 + 1 + 0x90 * 2; long long sh, da, db, pi; int pos; sscanf(p, "%lld %lld %lld %lld%n", &sh, &da, &db, &pi, &pos); p += pos;
            memset(&st, 0, sizeof st); st.word = (uint32_t)sh; st.dac_a = (uint32_t)da; st.dac_b = (uint32_t)db; pdcur = (uint32_t)pi; nev = 0;
            CK(fe_apply(&st, &pd, &o, img, cal, ch) == 0); unsigned k = 0; while (*p) { while (*p == ' ') p++; if (*p == '\n' || !*p) break; char kind = *p++; long long x = strtoll(p, &p, 10); p++; long long y = strtoll(p, &p, 10);
                CK(k < nev && evk[k] == (kind == 'P' ? 0u : 0x100u + (unsigned)x) && evv[k] == (uint32_t)(kind == 'P' ? x : y)); k++; } CK(k == nev); n[6]++; }
        else if (!strncmp(line, "INIT", 4)) { struct fe_state st; struct fe_pd pd = { prd2, pwr2, 0, cfg2 }; long long sh, pi; int pos; sscanf(line + 5, "%lld %lld%n", &sh, &pi, &pos); p = line + 5 + pos; memset(&st, 0, sizeof st); st.word = (uint32_t)sh; pdcur = (uint32_t)pi; nev = 0;
            CK(fe_init(&st, &pd) == 0); unsigned k = 0; while (*p) { while (*p == ' ') p++; if (*p == '\n' || !*p) break; char kind = *p++; long long x = strtoll(p, &p, 10); p++; long long y = strtoll(p, &p, 10); p++; long long z = strtoll(p, &p, 10); p++; long long w = strtoll(p, &p, 10);
                if (kind == 'P') { CK(k < nev && evk[k] == 0 && evv[k] == (uint32_t)x); k++; }
                else { (void)z; (void)w; CK(k + 1 < nev && evk[k] == 0x1000u + (x == 0x1c2086c ? 3u : 4u) && evv[k] == (uint32_t)y && evk[k + 1] == 0x2000u + (uint32_t)z * 16u + (uint32_t)w); k += 2; } }
            n[7]++; }
        else if (!strncmp(line, "DAC", 3)) { sscanf(line + 4, "%lld %lld %lld", &a, &b, &c); CK(fe_dac_word((uint32_t)a, (uint32_t)b) == (uint32_t)c); n[5]++; }
    }
    printf("R12 front end: gain %u pack %u shift %u b16 %u offset %u dac %u apply %u; %d checks, %d failures\n", n[0], n[1], n[2], n[3], n[4], n[5], n[6], checks, fails);
    return fails ? 1 : 0;
}
