/* R23: equivalence of fast_interp.c with stock 0x800064E0 / 0x8001331C (vectors produced by tests/emu_diff_r23_interp.py; the data pattern below is a controlled numerical
 * input replicated from that script - NOT an acquisition model). Usage: test_r23_interp_host VECTORS */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "fast_interp.h"
static int fails, checks;
#define CHK(c, ...) do { checks++; if (!(c)) { if (fails++ < 12) { printf("FAIL line %d: ", ln); printf(__VA_ARGS__); printf("\n"); } } } while (0)
static unsigned ln;
static uint32_t g_seed, g_inc, g_ph, g_amp, g_size;
struct frec { uint32_t start, count, chan; } flog[4]; static unsigned nf;
static uint8_t pat(uint32_t seed, uint32_t ch, uint32_t idx, uint32_t inc, uint32_t ph, int32_t amp)
{
    uint32_t x = (idx * inc + ph) & 0xFFFF, t = x < 32768 ? x : 65535 - x;
    uint32_t h = (((seed * 2654435761u) + ch * 40503u + idx * 2246822519u) >> 13) & 0xFFFF;
    int32_t v = 128 + ((((int32_t)t - 16384) * amp) >> 15) + (int32_t)(h % 7) - 3;
    return (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v);
}
static int fetch(void *c, uint8_t *dst, uint32_t start, uint32_t count, unsigned chan)
{
    (void)c; if (nf < 4) { flog[nf].start = start; flog[nf].count = count; flog[nf].chan = chan; } nf++;
    for (uint32_t k = 0; k < count; k++) dst[k] = pat(g_seed, chan, (start + k) % g_size, g_inc, g_ph, (int32_t)g_amp);
    return 0;
}
static int unhex(const char *s, uint8_t *o, unsigned n) { for (unsigned i = 0; i < n; i++) { unsigned v; if (sscanf(s + 2 * i, "%2x", &v) != 1) return -1; o[i] = (uint8_t)v; } return 0; }
static char buf[1 << 16]; static struct fi_work W;
int main(int argc, char **argv)
{
    if (argc < 2) return 2;
    FILE *f = fopen(argv[1], "r"); unsigned nr = 0, nfc = 0, refused = 0;
    if (!f) return 2;
    while (fgets(buf, sizeof buf, f)) {
        ln++;
        if (buf[0] == 'R') {
            long ns, n, s0, s2, clk, rate, nout; int pos = 0; static uint8_t in[400], exp[700], got[700]; uint16_t no = 0; struct fi_cfg c;
            if (sscanf(buf + 2, "%ld %ld %ld %ld %ld %ld %ld %n", &ns, &n, &s0, &s2, &clk, &rate, &nout, &pos) < 7) return 3;
            unhex(buf + 2 + pos, in, 400); unhex(buf + 2 + pos + 800 + 1, exp, (unsigned)nout);
            memset(&c, 0, sizeof c); c.ns = (uint32_t)ns; c.run = (uint8_t)s0; c.chb = (uint8_t)s2; c.clk = (uint32_t)clk; c.rate = rate;
            memset(got, 0xEE, sizeof got);
            int r = fi_resample(in, (uint32_t)n, c.ns, fi_pick_table(&c), got, &no);
            CHK(r == 0 && no == nout && !memcmp(got, exp, (size_t)nout), "resample ns=%ld n=%ld s0=%ld s2=%ld clk=%ld rate=%ld r=%d nout %u/%ld", ns, n, s0, s2, clk, rate, r, no, nout);
            nr++;
        } else if (buf[0] == 'F') {
            struct fi_cfg c; struct fi_state st; long v[18]; unsigned long stv[4]; int pos = 0; char *p = buf + 2; static uint8_t ea[680], eb[680];
            for (int i = 0; i < 18; i++) v[i] = strtol(p, &p, 10);
            for (int i = 0; i < 4; i++) stv[i] = strtoul(p, &p, 10);
            { char *q = strchr(p, ' ') + 1; char *e = strchr(q, ' '); char lg[200]; size_t L = (size_t)(e - q); memcpy(lg, q, L); lg[L] = 0; p = e + 1; (void)lg; }
            pos = (int)(p - buf); unhex(buf + pos, ea, 680); unhex(buf + pos + 1361, eb, 680);
            memset(&c, 0, sizeof c); memset(&st, 0, sizeof st);
            c.ns = (uint32_t)v[0]; c.run = v[6] != 0; c.chb = (uint8_t)v[1]; c.trig_b = (uint8_t)v[2]; c.slope = (uint8_t)v[3]; c.level = (int16_t)v[4]; c.level_stop = (int16_t)v[5]; c.head = (int32_t)v[7]; c.size = (int32_t)v[8];
            c.s38 = v[9]; c.tb64 = v[10]; c.clk = (uint32_t)v[11]; c.rate = v[12]; st.frame = (uint32_t)v[13]; g_seed = (uint32_t)v[14]; g_inc = (uint32_t)v[15]; g_ph = (uint32_t)v[16]; g_amp = (uint32_t)v[17]; g_size = (uint32_t)v[8];
            nf = 0; memset(&W, 0xEE, sizeof W);
            int r = fi_run(&c, &st, &W, fetch, 0); nfc++;
            if (r == FI_ERR_SHORT) { refused++; continue; }          /* stock would read stale buffer bytes: native fails closed (documented) */
            CHK(r == 0, "run r=%d ns=%u", r, c.ns);
            if (r) continue;
            CHK(st.frame == (uint32_t)stv[3] && st.adj0 == (uint32_t)stv[0] && st.u == (uint32_t)stv[2] && st.off4 == (uint32_t)stv[1], "state frame %u/%lu adj0 %u/%lu u %u/%lu off4 %u/%lu ns=%u", st.frame, stv[3], st.adj0, stv[0], st.u, stv[2], st.off4, stv[1], c.ns);
            CHK(!memcmp(W.outa, ea, W.nout[0]), "outA ns=%u s38=%ld", c.ns, (long)c.s38);
            if (c.chb) CHK(!memcmp(W.outb, eb, W.nout[1]), "outB ns=%u", c.ns);
            CHK(nf == (c.chb ? 3u : 2u), "fetch count %u", nf);
        }
    }
    printf("R23 interp: %u resample cases, %u driver cases (%u refused fail-closed), %d checks, %d failures\n", nr, nfc, refused, checks, fails);
    return fails ? 1 : 0;
}
