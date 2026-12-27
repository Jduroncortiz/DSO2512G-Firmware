#include <stdio.h>
#include <math.h>
#include <string.h>
#include "meas_stock.h"
#include "meas_time.h"
/* FW-DEV-02 CAL-01 continuation (analysis helper, not firmware). Quantifies SOFTWARE arithmetic effects only, against an independent double-precision reference:
 *   (1) gain divisors / gain word, (2) truncation of lr = vdiv/25, (3) dead-bands, (4) TOP/BASE 2-code bins, (5) position, (6) probe attenuation (display-side), (7) native 1/1024-code arithmetic.
 * It does NOT model the analogue front end and does not explain fpv191's whole nonlinear error. No correction tables are produced.
 * Build: cc -I shared_f1c100s/include tools/cal_quantify.c shared_f1c100s/src/meas_stock.c shared_f1c100s/src/meas_time.c -lm -o cal_quantify */
static double ref_v(int32_t vd, int64_t pos, int code) { return (double)(vd / 25) * (code - 128) - (double)pos; }
int main(void)
{
    static const int32_t VT[] = { 500, 1000, 2000, 5000, 10000, 20000, 50000, 100000, 200000, 500000, 1000000, 2000000, 5000000, 10000000 };
    static const uint16_t G[] = { 900, 970, 1000, 1010, 1100 };
    uint8_t b[300]; struct meas_stock_out o; struct meas_stock_tb t; struct meas_nom n;
    printf("== 1/5. gain word x divisor x position (stock engine / double reference), vdiv 1V, square wave codes +40/-30 about the baseline ==\nGAIN  POS(codes)  MAX     MIN     PP      AVG     RMS     TOP     BASE\n");
    for (unsigned g = 0; g < 5; g++) for (int pc = -40; pc <= 40; pc += 40) {
        int32_t vd = 1000000, lr = vd / 25; int64_t pos = (int64_t)pc * lr; double sq = 0, sm = 0; int i;
        for (i = 0; i < 300; i++) { b[i] = (uint8_t)((i / 50) % 2 ? 168 : 98); double v = ref_v(vd, pos, b[i]); sq += v * v; sm += v; }
        meas_stock_volts_n(b, 300, 168, 98, vd, pos, G[g], &o); meas_stock_topbase(b, 300, o.raw_max, o.raw_min, 168, 98, vd, pos, G[g], &t);
        double imax = ref_v(vd, pos, 168), imin = ref_v(vd, pos, 98);
        printf("%4u  %4d       %.4f  %.4f  %.4f  %.4f  %.4f  %.4f  %.4f\n", G[g], pc, imax ? o.max / imax : 0, imin ? o.min / imin : 0, (imax - imin) ? o.pp / (imax - imin) : 0, sm ? o.avg / (sm / 300) : 0, o.rms / sqrt(sq / 300), imax ? t.top / imax : 0, imin ? t.base / imin : 0);
    }
    printf("\n== 2. truncation of lr = vdiv/25: lost micro-volts per code and relative error (table vdivs are exact multiples of 25; arbitrary vdivs are bounded by 24/lr) ==\n");
    for (unsigned i = 0; i < 14; i++) printf("vdiv %8d lr %7d rem %2d  worst relative step error %.3g\n", VT[i], VT[i] / 25, VT[i] % 25, (VT[i] % 25) / (double)(VT[i] / 25 ? VT[i] / 25 : 1));
    printf("  arbitrary vdiv example 1234567: lr %d (exact %.2f) -> %.4f%% per full scale\n", 1234567 / 25, 1234567 / 25.0, 100.0 * (1234567 % 25) / 25.0 / (1234567 / 25.0));
    printf("\n== 3. dead-bands: stock forces MAX/MIN/PP to 0 within +/-vdiv/4 of ground and AVG/RMS within +/-vdiv/50 (see F2). Smallest signal that survives, in codes: ==\n");
    for (unsigned i = 0; i < 14; i += 3) printf("vdiv %8d: MAX/MIN band +/-%d uV = +/-%.1f codes; AVG/RMS band +/-%d uV = +/-%.2f codes\n", VT[i], VT[i] / 4, (VT[i] / 4) / (double)(VT[i] / 25), VT[i] / 50, (VT[i] / 50) / (double)(VT[i] / 25));
    printf("\n== 4. TOP/BASE 2-code bins: stock reports the lower edge of a 2-code bin -> 0..1 code error = 0..%.2f %% of a 6-division (150 code) span ==\n", 100.0 / 150.0);
    printf("\n== 5. position quantisation: pos = vdiv*off/25 is an integer multiple of lr; 1 code = 1/25 div = 4%% of a division. Position moves the readout by exactly pos (no gain on pos in the stock engine; gain is applied after subtraction so gain scales pos too). ==\n");
    printf("\n== 6. probe attenuation: the stock engine and the snapshot are ADC-input referred; x10/x100 is applied once by the consumer (display formatter / snapshot PROBE_X). Applying it in both places would be a x10/x100 error: guarded by tests (PROBE_X not pre-applied). ==\n");
    printf("\n== 7. native shared arithmetic (meas_nominal_pos: 1/1024-code mean, 1/32-code sqrt, mean^2 in 1/1024 code^2) vs double reference ==\nvdiv     n     mean_err_uV(max over 200 random)  rms_err  acrms_err\n");
    for (unsigned vi = 4; vi < 14; vi += 3) for (unsigned nn = 300; nn <= 3000; nn *= 10) {
        double em = 0, er = 0, ea = 0; uint32_t seed = 7; int32_t vd = VT[vi], lr = vd / 25;
        for (int k = 0; k < 200; k++) {
            int64_t sum = 0; uint64_t sq = 0; int vmin = 255, vmax = 0; double s1 = 0, s2 = 0; int32_t sc = 0; (void)sc;
            for (unsigned i = 0; i < nn; i++) { seed = seed * 1664525u + 1013904223u; int c = (int)(seed >> 24); int v = c - 128; sum += v; sq += (uint64_t)(v * v); if (v < vmin) vmin = v; if (v > vmax) vmax = v; { double x = (double)lr * v; s1 += x; s2 += x * x; } }
            if (meas_nominal_pos(vmin, vmax, (int32_t)sum, sq, nn, vd, 0, &n)) continue;
            double mean = s1 / nn, rms = sqrt(s2 / nn), ac = sqrt(fmax(0, s2 / nn - mean * mean));
            if (fabs(n.avg_uv - mean) > em) em = fabs(n.avg_uv - mean); if (fabs(n.rms_uv - rms) > er) er = fabs(n.rms_uv - rms); if (fabs(n.acrms_uv - ac) > ea) ea = fabs(n.acrms_uv - ac);
        }
        printf("%8d %5u  %10.1f  %10.1f  %10.1f   (lr %d)\n", vd, nn, em, er, ea, lr);
    }
    return 0;
}
