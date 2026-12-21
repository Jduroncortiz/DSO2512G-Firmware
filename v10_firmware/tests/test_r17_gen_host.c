/* R17: generator equivalence (stock table/word vectors from Unicorn) and register-sequence gates (address/order whitelist; no simulated output). */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "gen.h"
static int fails, checks;
#define CK(c) do { checks++; if (!(c)) { fails++; printf("FAIL %d: %s\n", __LINE__, #c); } } while (0)
static struct { uint8_t r; uint32_t v; } lg[1024]; static int nl, failat = -1;
static int w(uint8_t r, uint32_t v) { if (failat >= 0 && nl == failat) return -1; lg[nl].r = r; lg[nl].v = v; nl++; return 0; }
static const struct fpga_ops ops = { w };
static uint64_t fh(const uint16_t *t) { uint64_t h = 0xcbf29ce484222325ull; for (int i = 0; i < 256; i++) for (int b = 0; b < 2; b++) { h ^= (uint8_t)(t[i] >> (8 * b)); h *= 0x100000001b3ull; } return h; }
int main(int argc, char **argv)
{
    struct gen_state g; uint16_t t[256]; char ln[128]; FILE *f = fopen(argc > 1 ? argv[1] : "tests/vectors/r17_gen.txt", "r");
    gen_init(&g, 0); CK(f && g.cfg.enable == 0 && g.cfg.type == 0 && g.cfg.duty == 500 && g.cfg.freq01 == 10000 && g.cfg.amp == 2510);
    while (f && fgets(ln, sizeof ln, f)) {
        unsigned a, b, c; unsigned long long h; unsigned fr, du, rf, rd;
        if (sscanf(ln, "T %u %u %u %llx", &a, &b, &c, &h) == 4) { g.cfg.duty = b; g.cfg.amp = c; CK(gen_table_build(&g, (uint8_t)a, t) == GEN_OK && fh(t) == h); }
        else if (sscanf(ln, "W %u %u %u %u", &fr, &du, &rf, &rd) == 4) CK(gen_freq_word(fr) == rf && gen_duty_word(du) == rd);
    }
    if (f) fclose(f);
    CK(gen_table_build(&g, 8, t) == GEN_ERR_UNSUP && gen_table_build(&g, 6, t) == GEN_ERR_UNSUP);     /* unknown type / no ROM: refused */
    /* sequences: output stays off while the table is written, bit1 set last; only regs 6,0x10,0x11 touched */
    struct acq_hw_shadow sh = { 0, 1, 0 }; nl = 0; g.cfg.duty = 500; g.cfg.amp = 2510; g.cfg.type = 0;
    CK(gen_enable(&ops, &sh, &g) == GEN_OK && g.cfg.enable && (sh.reg6 & 3) == 3);
    CK(nl == 1 + 256 + 1 + 2 + 1 && lg[0].r == 6 && lg[0].v == 5 && lg[257].r == 6 && lg[257].v == 1 && lg[260].r == 6 && lg[260].v == 3);
    for (int i = 0; i < nl; i++) CK(lg[i].r == 6 || lg[i].r == 0x10 || lg[i].r == 0x11);
    nl = 0; CK(gen_disable(&ops, &sh, &g) == GEN_OK && !g.cfg.enable && (sh.reg6 & 2) == 0 && (sh.reg6 & 1) == 1 && lg[nl - 1].r == 6 && !(lg[nl - 1].v & 2));
    for (int i = 1; i < 257; i++) CK(lg[i].v == 0);                                                    /* zero table loaded */
    nl = 0; g.cfg.freq01 = 100000001u; CK(gen_enable(&ops, &sh, &g) == GEN_ERR_ARG && nl == 0);       /* limit check before any write */
    g.cfg.freq01 = 20000001u; g.cfg.type = 1; CK(gen_enable(&ops, &sh, &g) == GEN_ERR_ARG && nl == 0);
    g.cfg.freq01 = 10000; g.cfg.duty = 5; CK(gen_enable(&ops, &sh, &g) == GEN_ERR_ARG && nl == 0);
    g.cfg.duty = 500; sh.reg6 = 1; nl = 0; failat = 100; CK(gen_enable(&ops, &sh, &g) == GEN_ERR_HW && g.fault && !g.cfg.enable && (sh.reg6 & 2) == 0);
    failat = -1; nl = 0; CK(gen_enable(&ops, &sh, &g) == GEN_ERR_FAULT && nl == 0);                    /* latched fault blocks enable */
    gen_clear_fault(&g); CK(g.fault == 0);
    printf("R17 gen: %d checks, %d failures\n", checks, fails);
    return fails != 0;
}
