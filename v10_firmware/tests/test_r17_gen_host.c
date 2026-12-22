/* R17: generator equivalence (stock table/word vectors from Unicorn) and register-sequence gates (address/order whitelist; no simulated output). */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "gen.h"
static int fails, checks;
#define CK(c) do { checks++; if (!(c)) { fails++; printf("FAIL %d: %s\n", __LINE__, #c); } } while (0)
static struct { uint8_t r; uint32_t v; } lg[1024]; static int nl, failat = -1, nc, failn;     /* failn>0: calls nc in [failat, failat+failn) fail (R25-R1 failure-path checks); failn==0: legacy persistent failure once nl reaches failat */
static int w(uint8_t r, uint32_t v) { int c = nc++; if (failn ? (c >= failat && c < failat + failn) : (failat >= 0 && nl == failat)) return -1; lg[nl].r = r; lg[nl].v = v; nl++; return 0; }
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
    nl = 0; CK(gen_disable(&ops, &sh, &g) == GEN_OK && !g.cfg.enable && (sh.reg6 & 2) == 0 && (sh.reg6 & 1) == 1 && lg[0].r == 6 && !(lg[0].v & 2));
    for (int i = 2; i < 258; i++) CK(lg[i].v == 0);                                                    /* zero table loaded after the disable write (lg[0]) and the table-mode write (lg[1]) */
    nl = 0; g.cfg.freq01 = 100000001u; CK(gen_enable(&ops, &sh, &g) == GEN_ERR_ARG && nl == 0);       /* limit check before any write */
    g.cfg.freq01 = 20000001u; g.cfg.type = 1; CK(gen_enable(&ops, &sh, &g) == GEN_ERR_ARG && nl == 0);
    g.cfg.freq01 = 10000; g.cfg.duty = 5; CK(gen_enable(&ops, &sh, &g) == GEN_ERR_ARG && nl == 0);
    g.cfg.duty = 500; sh.reg6 = 1; nl = 0; failat = 100; CK(gen_enable(&ops, &sh, &g) == GEN_ERR_HW && g.fault && !g.cfg.enable && (sh.reg6 & 2) == 0);
    failat = -1; nl = 0; CK(gen_enable(&ops, &sh, &g) == GEN_ERR_FAULT && nl == 0);                    /* latched fault blocks enable */
    CK(g.out_state == GEN_OUT_UNKNOWN);                                                                 /* persistent transport failure: unconfirmed, not 'off' */
    gen_clear_fault(&g); CK(g.fault != 0);                                                              /* the latch cannot be cleared while the output state is unknown */
    nl = 0; nc = 0; failat = -1; failn = 0; CK(gen_recover(&ops, &sh, &g) == GEN_OK && g.fault == 0 && g.out_state == GEN_OUT_OFF && nl == 1 && lg[0].r == 6 && !(lg[0].v & 6));
    /* R25-R1 generator failure paths */
    gen_init(&g, 0); sh.reg6 = 1; CK(g.out_state == GEN_OUT_UNCONFIRMED);
    nl = 0; nc = 0; CK(gen_enable(&ops, &sh, &g) == GEN_OK && g.out_state == GEN_OUT_ON && (sh.reg6 & 2));
    /* (1) disable while enabled: the FIRST write clears bit1 and no later write sets it again; the table is touched only after that */
    nl = 0; nc = 0; CK(gen_disable(&ops, &sh, &g) == GEN_OK && g.out_state == GEN_OUT_OFF && nl == 1 + 1 + 256 + 1 + 2 && lg[0].r == 6 && !(lg[0].v & 2));
    for (int i = 0; i < nl; i++) CK(lg[i].r != 6 || !(lg[i].v & 2));                                    /* never restores the previous enabled state */
    for (int i = 0; i < nl; i++) CK(lg[i].r != 0x10 || i > 0);                                          /* no table/DDS write precedes the disable */
    /* (2) disable write itself fails (both attempts): table untouched, state UNKNOWN, fault latched, activation inhibited */
    nl = 0; nc = 0; CK(gen_enable(&ops, &sh, &g) == GEN_OK);
    nl = 0; nc = 0; failat = 0; failn = 2; CK(gen_disable(&ops, &sh, &g) == GEN_ERR_HW && g.out_state == GEN_OUT_UNKNOWN && g.fault && !g.cfg.enable && nl == 0); failn = 0; failat = -1;
    nl = 0; nc = 0; CK(gen_enable(&ops, &sh, &g) == GEN_ERR_FAULT && nl == 0);
    /* (3) first disable attempt fails, the bounded second attempt succeeds */
    gen_init(&g, 0); sh.reg6 = 1; nl = 0; nc = 0; CK(gen_enable(&ops, &sh, &g) == GEN_OK);
    nl = 0; nc = 0; failat = 0; failn = 1; CK(gen_disable(&ops, &sh, &g) == GEN_OK && g.out_state == GEN_OUT_OFF && !(sh.reg6 & 2)); failn = 0; failat = -1;
    /* (4) failed FINAL enable write: bounded best-effort disable follows, fault latched, state OFF only because that write was acknowledged */
    gen_init(&g, 0); sh.reg6 = 1; nl = 0; nc = 0; failat = 1 + 256 + 1 + 2 + 1 - 1; failn = 1;           /* call index of the final reg-6 write */
    CK(gen_enable(&ops, &sh, &g) == GEN_ERR_HW && g.fault == GEN_ERR_HW && !g.cfg.enable && g.out_state == GEN_OUT_OFF && !(sh.reg6 & 2) && lg[nl - 1].r == 6 && !(lg[nl - 1].v & 2));
    failn = 0; failat = -1; nl = 0; nc = 0; CK(gen_enable(&ops, &sh, &g) == GEN_ERR_FAULT && nl == 0);    /* latched fault blocks activation even though the disable was acknowledged */
    gen_clear_fault(&g); CK(g.fault == 0);                                                              /* explicit clear is allowed only because the output state is OFF */
    /* (5) failed final enable write AND failed disable attempts: UNKNOWN, no shadow bit claims the output is on */
    gen_init(&g, 0); sh.reg6 = 1; nl = 0; nc = 0; failat = 1 + 256 + 1 + 2 + 1 - 1; failn = 3;
    CK(gen_enable(&ops, &sh, &g) == GEN_ERR_HW && g.out_state == GEN_OUT_UNKNOWN && g.fault && !g.cfg.enable && !(sh.reg6 & 2)); failn = 0; failat = -1;
    gen_clear_fault(&g); CK(g.fault != 0);
    /* (6) failure in the middle of the table write during enable: output never raised, disable attempted */
    gen_init(&g, 0); sh.reg6 = 1; nl = 0; nc = 0; failat = 100; failn = 1;
    CK(gen_enable(&ops, &sh, &g) == GEN_ERR_HW && g.fault && g.out_state == GEN_OUT_OFF && !(sh.reg6 & 2)); failn = 0; failat = -1;
    for (int i = 0; i < nl; i++) CK(lg[i].r != 6 || !(lg[i].v & 2));
    /* (7) table-load failure inside disable (after an acknowledged disable): output stays OFF, fault latched, table-mode exit attempted */
    gen_init(&g, 0); sh.reg6 = 1; nl = 0; nc = 0; CK(gen_enable(&ops, &sh, &g) == GEN_OK);
    nl = 0; nc = 0; failat = 5; failn = 1; CK(gen_disable(&ops, &sh, &g) == GEN_ERR_HW && g.fault && g.out_state == GEN_OUT_OFF && !(sh.reg6 & 6)); failn = 0; failat = -1;
    /* (8) acquisition arm/disarm never restore or raise bit1 */
    gen_init(&g, 0); sh.reg6 = 0; nl = 0; nc = 0; CK(gen_disable(&ops, &sh, &g) == GEN_OK);
    CK(acq_arm_reg(&ops, &sh) == 0 && !(sh.reg6 & 2) && acq_disarm_reg(&ops, &sh) == 0 && !(sh.reg6 & 2));
    printf("R17 gen: %d checks, %d failures\n", checks, fails);
    return fails != 0;
}
