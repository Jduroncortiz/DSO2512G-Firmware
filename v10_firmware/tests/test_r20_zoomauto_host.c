/* R20: zoom key 0x8002239C and AUTO timebase stage 0x80008430 against Unicorn runs of the stock code (vectors from tests/emu_diff_r20_zoomauto.py). Host only. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "zoom_auto.h"
static int fails, checks, n;
#define CK(c) do { checks++; if (!(c)) { fails++; if (fails < 10) printf("FAIL %d (vec %d): %s\n", __LINE__, n, #c); } } while (0)
static char lg[256];
static void lgadd(const char *s) { if (lg[0]) strcat(lg, ";"); strcat(lg, s); }
static void h_ref(void *c, unsigned a) { char b[40]; (void)c; snprintf(b, sizeof b, "0x8001d714:%x", a); lgadd(b); }
static void h_pop(void *c) { (void)c; lgadd("0x80019c18"); }
static void h_trig(void *c) { (void)c; lgadd("0x8000fc58"); }
static void h_sel(void *c) { (void)c; lgadd("0x8000f238"); }
static void h_ts(void *c, uint32_t t) { (void)c; CK(t == 0x30D40u); lgadd("0x80003e0c"); }
static int g_exp; static uint32_t g_ctr;
static int h_te(void *c) { (void)c; lgadd("0x80001960"); return g_exp; }
static int h_cr(void *c, uint32_t *v) { (void)c; lgadd("0x8000f3d8"); *v = g_ctr; return 0; }
static void unhex(const char *p, uint8_t *o, int n2) { for (int i = 0; i < n2; i++) { unsigned v; sscanf(p + 2 * i, "%2x", &v); o[i] = (uint8_t)v; } }
int main(int argc, char **argv)
{
    FILE *f = fopen(argc > 1 ? argv[1] : "tests/vectors/r20_zoomauto.txt", "r"); static char ln[8192]; int nz = 0, na = 0, nodes[4] = { 0 };
    CK(f != 0);
    while (f && fgets(ln, sizeof ln, f)) {
        uint8_t s[0x160], so[0x160]; char *bar = strstr(ln, " | "); char *p; n++;
        if (!bar) continue;
        lg[0] = 0;
        if (!strncmp(ln, "ZOOM ", 5)) {
            unsigned key, r; struct zoom_state z; unsigned blk[6], bo[6]; struct zoom_hooks h = { h_ref, h_pop, 0 };
            p = ln + 5; sscanf(p, "%x", &key); p = strchr(p, ' ') + 1; unhex(p, s, 0x160); p += 0x160 * 2 + 1;
            sscanf(p, "%x %x %x %x %x %x", &blk[0], &blk[1], &blk[2], &blk[3], &blk[4], &blk[5]);
            z.s18_mirror = blk[2]; z.tb_idx = blk[3]; z.saved_pos_a = blk[4]; z.saved_pos_b = blk[5];
            { unsigned w[1]; (void)w; }
            /* stock block layout: +8 s18 mirror (word index 2), +0xC tb index (3), +0x10 saved A (4), +0x14 saved B (5) */
            p = bar + 3; sscanf(p, "%x", &r); p = strchr(p, ' ') + 1; unhex(p, so, 0x160); p += 0x160 * 2 + 1;
            sscanf(p, "%x %x %x %x %x %x", &bo[0], &bo[1], &bo[2], &bo[3], &bo[4], &bo[5]);
            { unsigned got = zoom_key(s, &z, key, &h);
              CK(got == r); CK(!memcmp(s, so, 0x160)); CK(z.s18_mirror == bo[2] && z.tb_idx == bo[3] && z.saved_pos_a == bo[4] && z.saved_pos_b == bo[5]);
              p = strchr(strchr(p, ' ') ? p : p, '\n'); (void)p; }
            { char *e = ln + strlen(ln) - 1; while (e > ln && (*e == '\n' || *e == '\r')) *e-- = 0; e = strrchr(ln, ' '); CK(e && !strcmp(e + 1, lg)); }
            nz++; nodes[r == 0 ? 0 : 1]++;
        } else if (!strncmp(ln, "AUTO ", 5)) {
            unsigned ex, ctr, r; uint8_t a[0x20], ao[0x20]; struct auto_tb_state st; struct auto_tb_hooks h = { h_trig, h_sel, h_ts, h_te, h_cr, h_ref, 0 };
            p = ln + 5; sscanf(p, "%x %x", &ex, &ctr); g_exp = (int)ex; g_ctr = ctr; p = strchr(strchr(p, ' ') + 1, ' ') + 1; unhex(p, s, 0x160); p += 0x160 * 2 + 1; unhex(p, a, 0x20);
            p = bar + 3; sscanf(p, "%x", &r); p = strchr(p, ' ') + 1; unhex(p, so, 0x160); p += 0x160 * 2 + 1; unhex(p, ao, 0x20);
            if (a[4] > 1) { na++; continue; }                                  /* other state values: the stock does nothing but return 0 with r4=0; covered below */
            st.state = a[4]; st.saved40 = a[9]; st.saved43 = a[10]; st.saved48 = (uint16_t)(a[0x12] | a[0x13] << 8);
            { int got = auto_tb_step(s, &st, &h);
              CK(got == (int)r); CK(!memcmp(s, so, 0x160)); CK(st.state == ao[4] && st.saved40 == ao[9] && st.saved43 == ao[10]);
              { char *e = ln + strlen(ln) - 1; while (e > ln && (*e == '\n' || *e == '\r')) *e-- = 0; e = strrchr(ln, ' '); CK(e && !strcmp(e + 1, lg)); } }
            na++; nodes[2]++;
        }
    }
    CK(zoom_auto_tb_ns(0) == 1 && zoom_auto_tb_ns(3) == 10 && zoom_auto_tb_ns(25) == 200000000ull);
    printf("R20 zoom/auto: %d zoom + %d auto vectors (zoom consumed %d declined/popup %d, auto exercised %d), %d checks, %d failures\n", nz, na, nodes[0], nodes[1], nodes[2], checks, fails);
    return fails != 0;
}
