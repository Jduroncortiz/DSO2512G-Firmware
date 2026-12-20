/* R14 host test: keypad state machine vs vectors produced by executing stock 0x80012764 in the ARM model (tests/emu_diff_r14_key.py). Stimuli are random PD/PE read values. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "keypad.h"
static int fails, checks;
#define CK(c) do { checks++; if (!(c)) { fails++; if (fails < 10) printf("FAIL %s:%d %s (line %u)\n", __FILE__, __LINE__, #c, vec); } } while (0)
static uint32_t pdv[4096], pev[1024], wr[8192], beeps[256]; static unsigned pdi, pei, nw, nb, ndel, vec;
static uint32_t prd(void *c) { (void)c; return pdi < 4096 ? pdv[pdi++] : 0; }
static void pwr(void *c, uint32_t v) { (void)c; if (nw < 8192) wr[nw] = v; nw++; }
static uint32_t perd(void *c) { (void)c; return pei < 1024 ? pev[pei++] : 0; }
static void dly(void *c, uint32_t u) { (void)c; (void)u; ndel++; }
static void bp(void *c, uint32_t d) { (void)c; if (nb < 256) beeps[nb] = d; nb++; }
static unsigned parse_list(char **p, uint32_t *o, unsigned max) { unsigned n = 0; while (**p && **p != '|') { while (**p == ' ') (*p)++; if (**p == '|') break; if (**p == '-' ) { (*p)++; break; } char *e; unsigned long v = strtoul(*p, &e, 16); if (e == *p) break; if (n < max) o[n] = (uint32_t)v; n++; *p = e; } return n; }
int main(int argc, char **argv)
{
    FILE *f = fopen(argc > 1 ? argv[1] : "tests/vectors/r14_key_vectors.txt", "r"); static char line[1 << 20]; unsigned nv = 0;
    if (!f) { puts("no vectors"); return 2; }
    while (fgets(line, sizeof line, f)) {
        unsigned ticks; long init[11]; char *p = line + 4; int pos; vec = nv;
        sscanf(p, "%u%n", &ticks, &pos); p += pos; for (int i = 0; i < 11; i++) { sscanf(p, "%ld%n", &init[i], &pos); p += pos; }
        p = strchr(p, '|') + 1; unsigned npd = parse_list(&p, pdv, 4096); p = strchr(p, '|') + 1; unsigned npe = parse_list(&p, pev, 1024); p = strchr(p, '|') + 1;
        char *snaps = p; p = strchr(p, '|'); *p = 0; p++;
        uint32_t wl[8192]; unsigned nwl = 0; while (*p == ' ') p++; if (*p == '-') { p++; } else nwl = parse_list(&p, wl, 8192);
        p = strchr(p, '|') + 1; uint32_t bl[256]; unsigned nbl = 0; while (*p == ' ') p++; if (*p == '-') p++; else { while (*p && *p != '|') { char *e; unsigned long v = strtoul(p, &e, 10); if (e == p) break; bl[nbl++] = (uint32_t)v; p = e; } }
        p = strchr(p, '|') + 1; unsigned edel, epdi, epei; sscanf(p, "%u %u %u", &edel, &epdi, &epei);
        struct kp k; kp_init(&k); k.st = (uint8_t)init[0]; k.key = (uint8_t)init[1]; k.cnt = (uint8_t)init[2]; k.f6 = (uint8_t)init[3]; k.cnt_c = (uint32_t)init[4];
        struct fe_state fs; memset(&fs, 0, sizeof fs); fs.word = (uint32_t)init[5]; uint8_t img[0x159]; memset(img, 0, sizeof img);
        img[1] = (uint8_t)init[6]; img[0x131] = (uint8_t)init[7]; img[0x140] = (uint8_t)init[8]; img[0xEB] = (uint8_t)init[9]; img[0x142] = (uint8_t)init[10];
        struct fe_pd pd = { prd, pwr, 0, 0 }; struct kp_hw hw = { perd, dly, bp, 0 }; pdi = pei = nw = nb = ndel = 0;
        for (unsigned t = 0; t < ticks; t++) {
            char exp[64]; unsigned i = 0; while (*snaps == ' ') snaps++; while (*snaps && *snaps != ' ' && i < 63) exp[i++] = *snaps++; exp[i] = 0;
            kp_step(&k, &fs, &pd, &hw, img, 1);
            
            /* compare structured: stock bytes [0..7] = st,key,cnt,st2,b4,ev,f6,0 ; cnt_c ; word ; 0 ; s140 ; sEB */
            char g2[64]; snprintf(g2, sizeof g2, "%02x%02x%02x%02x%02x%02x%02x%02x", k.st, k.key, k.cnt, 0, 0, k.ev, k.f6, 0);
            uint32_t cc = k.cnt_c, wd = fs.word; char tail[40]; snprintf(tail, sizeof tail, "%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x", cc & 255, (cc >> 8) & 255, (cc >> 16) & 255, cc >> 24, wd & 255, (wd >> 8) & 255, (wd >> 16) & 255, wd >> 24, 0, 0, 0, 0, img[0x140], img[0xEB]);
            char full[160]; snprintf(full, sizeof full, "%s%s", g2, tail); CK(!strcmp(full, exp));
        }
        CK(nw == nwl); for (unsigned i = 0; i < nwl && i < nw && i < 8192; i++) CK(wr[i] == wl[i]);
        CK(nb == nbl); for (unsigned i = 0; i < nbl && i < nb; i++) CK(beeps[i] == bl[i]);
        CK(ndel == edel && pdi == epdi && pei == epei); (void)npd; (void)npe; nv++;
    }
    printf("R14 key: %u vectors, %d checks, %d failures\n", nv, checks, fails); return fails != 0;
}
