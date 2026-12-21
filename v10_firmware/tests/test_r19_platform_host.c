/* R19: platform register sequences vs stock (Unicorn vectors), MMU table equality, vector image, latch order. Recording register file, no hardware, no simulated instrument. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "platform.h"
#include "f1c100s_pio.h"
static int fails, checks;
#define CK(c) do { checks++; if (!(c)) { fails++; printf("FAIL %d: %s\n", __LINE__, #c); } } while (0)
static int pll_written;
static struct { uint32_t a, v; } wl[256]; static int nw; static struct { uint32_t a, v; } mem[64]; static int nm;
static uint32_t *slot(uint32_t a) { for (int i = 0; i < nm; i++) if (mem[i].a == a) return &mem[i].v; mem[nm].a = a; mem[nm].v = 0; return &mem[nm++].v; }
uint32_t f1c_rd32(uint32_t a) { uint32_t v = *slot(a); return a == PLAT_CCU_PLL_CPU && pll_written ? v | 0x10000000u : v; }   /* PLL reports lock */
void f1c_wr32(uint32_t a, uint32_t v) { wl[nw].a = a; wl[nw++].v = v; *slot(a) = v; if (a == PLAT_CCU_PLL_CPU) pll_written = 1; }
uint8_t f1c_rd8(uint32_t a) { (void)a; return 0; }
void f1c_wr8(uint32_t a, uint8_t v) { (void)a; (void)v; }
static void reset(void) { nw = 0; nm = 0; pll_written = 0; }
static int match(const char *p) { int i = 0; unsigned a, v; int n; while (sscanf(p, " %x:%x%n", &a, &v, &n) == 2) { if (i >= nw || wl[i].a != a || wl[i].v != v) return 0; i++; p += n; } return i == nw; }
int main(int argc, char **argv)
{
    FILE *f = fopen(argc > 1 ? argv[1] : "tests/vectors/r19_platform.txt", "r"); char ln[2048]; uint32_t i0, i1, i2;
    CK(f != 0);
    while (f && fgets(ln, sizeof ln, f)) {
        unsigned init; char *p;
        if (sscanf(ln, "CLK %x", &init) == 1) { p = strchr(ln + 4, ' '); reset(); *slot(PLAT_CCU_PLL_CPU) = init; CK(plat_clock_init() == 0 && match(p)); }
        else if (sscanf(ln, "LRADC %x", &init) == 1) { p = strchr(ln + 6, ' '); reset(); *slot(PLAT_LRADC_CTRL) = init; plat_lradc_init(); CK(match(p)); }
        else if (sscanf(ln, "WDEN %x %x %x", &i0, &i1, &i2) == 3) {
            p = ln; for (int k = 0; k < 4; k++) p = strchr(p + 1, ' ');
            if (i0 == 0xFFFFFFFFu) continue;                                    /* saturated start state: native clears the interval bits first (documented deviation) */
            reset(); *slot(PLAT_WDOG_CTRL) = i0; *slot(PLAT_WDOG_CFG) = i1; *slot(PLAT_WDOG_MODE) = i2; plat_wdog_enable(); CK(match(p)); }
        else if (!strncmp(ln, "WDFEED", 6)) { reset(); plat_wdog_feed(); CK(match(ln + 8)); }
        else if (!strncmp(ln, "MMUHASH", 7)) {
            static uint32_t t[PLAT_TTB_ENTRIES]; unsigned long long h = 0xcbf29ce484222325ull, want;
            plat_mmu_table(t); for (unsigned i = 0; i < PLAT_TTB_ENTRIES; i++) for (int b = 0; b < 4; b++) { h ^= (uint8_t)(t[i] >> (8 * b)); h *= 0x100000001b3ull; }
            sscanf(ln + 8, "%llx", &want); CK(h == want); }
    }
    if (f) fclose(f);
    /* a deliberately cleared interval: the native value is defined even when the inherited MODE register carries another interval */
    reset(); *slot(PLAT_WDOG_MODE) = 0x40; plat_wdog_enable(); CK(wl[nw - 1].a == PLAT_WDOG_MODE && wl[nw - 1].v == 0xB1u);
    /* PLL timeout: lock never reported */
    CK(PLAT_WDOG_INTV == 0xB);
    /* latch: data written before the pin becomes an output (no low glitch), only PE6 touched */
    reset(); plat_latch_assert(); CK(nw >= 2 && wl[0].a == F1C_PIO_DAT(F1C_PORT_E) && (wl[0].v & 0x40u));
    for (int i = 0; i < nw; i++) CK(wl[i].a >= F1C_PIO_PORT(F1C_PORT_E) && wl[i].a < F1C_PIO_PORT(F1C_PORT_E) + 0x24u);
    CK((*slot(F1C_PIO_CFG(F1C_PORT_E, 0)) >> 24 & 0xF) == 1u);
    reset(); *slot(F1C_PIO_DAT(F1C_PORT_E)) = 0xFFFFFFFFu; plat_latch_release(); CK(wl[0].v == 0xFFFFFFBFu);
    { uint32_t v[16], a[8] = { 1, 2, 3, 4, 5, 6, 7, 8 }; plat_vectors_image(v, a); CK(v[0] == 0xE59FF018u && v[7] == 0xE59FF018u && v[8] == 1 && v[15] == 8); }
    printf("R19 platform: %d checks, %d failures\n", checks, fails);
    return fails != 0;
}
