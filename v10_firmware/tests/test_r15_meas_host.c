/* V10-R15: native meas_stock_volts vs stock engine 0x80006AD4 (soft-float helpers executed unmodified in the ARM model). */
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <stdlib.h>
#include <math.h>
#include "meas_stock.h"
static int hx(const char *s, uint8_t *o, int n) { for (int i = 0; i < n; i++) { unsigned v; if (sscanf(s + 2 * i, "%2x", &v) != 1) return -1; o[i] = (uint8_t)v; } return 0; }
static int64_t rd64(const uint8_t *p) { int64_t v; memcpy(&v, p, 8); return v; }
int main(int argc, char **argv)
{
    FILE *f = fopen(argc > 1 ? argv[1] : "tests/vectors/r15_meas_vectors.txt", "r"); if (!f) { puts("no vectors"); return 1; }
    static char line[16384], hb[6100], ho[260], hg[70], hg2[70], hi[260], eng[8]; long checks = 0, fail = 0; int nv = 0;
    while (fgets(line, sizeof line, f)) {
        int chan, smax, smin, s0, vdiv, gain, n, s1 = 0, tbi = 0; long long pr, ps; uint8_t buf[3000], o[0x68], g[32], g2[32], init[0x68];
        if (!strncmp(line, "ME ", 3)) {
            struct meas_stock_out m;
            if (sscanf(line, "ME %d %d %d %d %d %lld %lld %d %d %6000s %259s %69s %259s", &chan, &smax, &smin, &s0, &vdiv, &pr, &ps, &gain, &n, hb, ho, hg, hi) != 13) continue;
            hx(hb, buf, n); hx(ho, o, 0x68); hx(hg, g, 32); hx(hi, init, 0x68);
            meas_stock_volts_n(buf, (uint32_t)n, (uint8_t)smax, (uint8_t)smin, vdiv, s0 ? pr : ps, (uint16_t)gain, &m);
            const struct { const char *n; int64_t a, b; } c[] = { { "pp", m.pp, rd64(o) }, { "max", m.max, rd64(o + 0x20) }, { "min", m.min, rd64(o + 0x28) }, { "avg", m.avg, rd64(o + 0x30) }, { "rms", m.rms, rd64(o + 0x38) } };
            for (int i = 0; i < 5; i++) { checks++; if (c[i].a != c[i].b) { fail++; if (fail < 8) printf("v%d %s ch%d vdiv %d smax %d smin %d s0 %d gain %d: native %lld stock %lld\n", nv, c[i].n, chan, vdiv, smax, smin, s0, gain, (long long)c[i].a, (long long)c[i].b); } }
            { int16_t a, b; memcpy(&a, g + (chan ? 10 : 6), 2); memcpy(&b, g + (chan ? 12 : 8), 2); checks += 2; if (a != m.raw_max || b != m.raw_min) { fail++; if (fail < 8) printf("v%d raw minmax\n", nv); } }
            { uint8_t exp[0x68]; memcpy(exp, init, 0x68); memcpy(exp, o, 8); memcpy(exp + 0x20, o + 0x20, 0x20); checks++; if (memcmp(exp, o, 0x68)) { fail++; if (fail < 8) printf("v%d: engine wrote outside its fields\n", nv); } }
            nv++; continue;
        }
        if (sscanf(line, "%3s %d %d %d %d %d %lld %lld %d %d %d %d %6000s %69s %259s %69s %259s", eng, &chan, &smax, &smin, &s0, &vdiv, &pr, &ps, &gain, &n, &s1, &tbi, hb, hg, ho, hg2, hi) != 17) continue;
        hx(hb, buf, n); hx(hg, g, 32); hx(ho, o, 0x68); hx(hg2, g2, 32); hx(hi, init, 0x68);
        int16_t rmax, rmin; memcpy(&rmax, g + (chan ? 10 : 6), 2); memcpy(&rmin, g + (chan ? 12 : 8), 2);
        uint8_t exp[0x68]; memcpy(exp, init, 0x68);
        if (!strcmp(eng, "TB")) {
            struct meas_stock_tb t; meas_stock_topbase(buf, (uint32_t)n, rmax, rmin, (uint8_t)smax, (uint8_t)smin, vdiv, s0 ? pr : ps, (uint16_t)gain, &t);
            const int64_t e[3] = { rd64(o + 8), rd64(o + 0x10), rd64(o + 0x18) }; const int64_t a[3] = { t.span, t.top, t.base };
            for (int i = 0; i < 3; i++) { checks++; if (a[i] != e[i]) { fail++; if (fail < 8) printf("v%d TB[%d] ch%d n%d vdiv %d: native %lld stock %lld\n", nv, i, chan, n, vdiv, (long long)a[i], (long long)e[i]); } }
            memcpy(exp + 8, o + 8, 0x18); checks++; if (memcmp(exp, o, 0x68)) { fail++; if (fail < 8) printf("v%d TB wrote outside its fields\n", nv); }
            checks++; if (memcmp(g, g2, 32)) { fail++; if (fail < 8) printf("v%d TB changed globals\n", nv); }
        } else {
            struct meas_stock_fq q; uint64_t tb; memcpy(&tb, (const uint8_t[8]){0}, 8); { int tix = tbi; tb = (uint64_t)((int[]){1, 2, 5}[tix % 3]); for (int k = 0; k < tix / 3; k++) tb *= 10; }
            uint32_t g14; memcpy(&g14, g + 0x14, 4);
            meas_stock_freq(buf, (uint32_t)n, rmax, rmin, (uint8_t)smax, (uint8_t)smin, (uint8_t)s1, (uint8_t)tbi, tb, g14, &q);
            const int64_t e[4] = { rd64(o + 0x40), rd64(o + 0x48), rd64(o + 0x50), rd64(o + 0x58) }; const int64_t a[4] = { q.t_hi, q.t_lo, q.period, q.freq };
            for (int i = 0; i < 4; i++) { checks++; if (a[i] != e[i]) { fail++; if (fail < 8) printf("v%d FQ[%d] ch%d n%d s1 %d tbi %d: native %lld stock %lld\n", nv, i, chan, n, s1, tbi, (long long)a[i], (long long)e[i]); } }
            uint16_t dh, dl, pg; memcpy(&dh, o + 0x60, 2); memcpy(&dl, o + 0x62, 2); memcpy(&pg, g2 + (chan ? 4 : 2), 2); checks += 3;
            if (dh != q.duty_hi || dl != q.duty_lo || pg != q.pairs) { fail++; if (fail < 8) printf("v%d FQ duty/pairs %u %u %u vs %u %u %u\n", nv, q.duty_hi, q.duty_lo, q.pairs, dh, dl, pg); }
            memcpy(exp + 0x40, o + 0x40, 0x28); checks++; if (memcmp(exp, o, 0x68)) { fail++; if (fail < 8) printf("v%d FQ wrote outside its fields\n", nv); }
        }
        nv++;
    }
    /* sqrt: correctly rounded vs the host FPU (hardware sqrt is IEEE correctly rounded) */
    { uint32_t s = 12345; for (int i = 0; i < 200000; i++) { s = s * 1664525u + 1013904223u; uint32_t y = i < 3000 ? (uint32_t)i : (i < 100000 ? s >> (s & 15) : s % 2000000001u); union { uint64_t u; double d; } r; r.u = meas_sqrt_bits(y); checks++; if (r.d != sqrt((double)y)) { fail++; if (fail < 8) printf("sqrt(%u) mismatch\n", y); } } }
    printf("R15 meas engines 0x80006AD4/0x800061AC/0x800066C8: %d vectors, %ld checks, %ld failures\n", nv, checks, fail);
    return fail != 0;
}
