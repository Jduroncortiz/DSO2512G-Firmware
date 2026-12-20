/* V10-R15: native ctl_main_key vs the stock handler 0x80013520 (vectors from emu_diff_r15_mainkey.py). */
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <stdlib.h>
#include "ctl_keys.h"
#define N 0x158
static char g_log[64]; static int g_n;
static void dv(void *c) { (void)c; g_n += sprintf(g_log + g_n, g_n ? " D" : "D"); }
static void b17(void *c, int v) { (void)c; g_n += sprintf(g_log + g_n, g_n ? " B%d" : "B%d", v); }
static void pu(void *c, int w) { (void)c; g_n += sprintf(g_log + g_n, g_n ? " P%x" : "P%x", w == CTL_POPUP_CH2 ? 0x80013888u : 0x80013890u); }
static int hex(const char *s, uint8_t *o, int n) { for (int i = 0; i < n; i++) { unsigned v; if (sscanf(s + 2 * i, "%2x", &v) != 1) return -1; o[i] = (uint8_t)v; } return 0; }
int main(int argc, char **argv)
{
    FILE *f = fopen(argc > 1 ? argv[1] : "tests/vectors/r15_mainkey_vectors.txt", "r"); if (!f) { puts("no vectors"); return 1; }
    static char line[4096]; long checks = 0, fail = 0; int nv = 0;
    struct ctl_hooks h = { dv, b17, pu, 0 };
    while (fgets(line, sizeof line, f)) {
        unsigned key; char a[2 * N + 8], b[2 * N + 8], lg[64]; uint8_t in[N], want[N];
        if (sscanf(line, "MK %u %695s %695s %63[^\n]", &key, a, b, lg) != 4) continue;
        hex(a, in, N); hex(b, want, N); g_n = 0; g_log[0] = 0;
        ctl_main_key(in, key, &h);
        checks++; if (memcmp(in, want, N)) { fail++; if (fail < 4) { for (int i = 0; i < N; i++) if (in[i] != want[i]) { printf("key %x byte %x: native %02x stock %02x\n", key, i, in[i], want[i]); break; } } }
        checks++; if (strcmp(g_n ? g_log : "-", lg)) { fail++; if (fail < 4) printf("key %x hooks native '%s' stock '%s'\n", key, g_n ? g_log : "-", lg); }
        nv++;
    }
    /* position limit 0x80010534 closed forms */
    { int32_t v[] = { 500, 1000, 2000, 5000, 10000, 20000, 50000, 100000, 200000, 500000, 1000000, 2000000, 5000000, 10000000 };
      for (int i = 0; i < 14; i++) { checks++; if (ctl_pos_limit_uv(v[i]) != 8LL * v[i]) { fail++; printf("poslimit %d -> %lld\n", v[i], (long long)ctl_pos_limit_uv(v[i])); } } }
    printf("R15 main key: %d vectors, %ld checks, %ld failures\n", nv, checks, fail);
    return fail != 0;
}
