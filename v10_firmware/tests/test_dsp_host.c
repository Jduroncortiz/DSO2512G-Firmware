/* FW-DEV-03 host verification of shared_f1c100s/src/dsp.c against independent double-precision references (direct DFT, exact arithmetic for math channels).
 * HOST algorithm verification only: not ARM execution, not physical validation. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "dsp.h"
static int checks, fails;
#define CK(c) do { checks++; if (!(c)) { fails++; printf("FAIL %d: %s\n", __LINE__, #c); } } while (0)
static double maxerr_all;
static double ref_mag(const uint8_t *d, unsigned N, int win, int rm, double *mag)
{
    double mean = 0, worst = 0; unsigned i, k;
    if (rm) { for (i = 0; i < N; i++) mean += ((int)d[i] - 128) * 256.0; mean /= N; }
    for (k = 0; k <= N / 2; k++) {
        double re = 0, im = 0;
        for (i = 0; i < N; i++) {
            double w = win ? 0.5 * (1 - cos(2 * M_PI * i / N)) : 1.0, x = ((int)d[i] - 128) * 256.0 - mean;
            re += x * w * cos(2 * M_PI * k * i / N); im -= x * w * sin(2 * M_PI * k * i / N);
        }
        mag[k] = sqrt(re * re + im * im) / N;
    }
    (void)worst; return 0;
}
static struct dsp_fft_res R;
static double cmp(const uint8_t *d, unsigned N, int win, int rm, const struct dsp_timing *t)
{
    static double ref[513]; double e = 0; unsigned k;
    CK(dsp_fft_run(&R, d, N, N, win, rm, t) == DF_OK); ref_mag(d, N, win, rm, ref);
    for (k = 0; k <= N / 2; k++) { double x = fabs(ref[k] - R.mag[k]); if (x > e) e = x; }
    if (e > maxerr_all) maxerr_all = e;
    if (e > 5.0) printf("info: N=%u win=%d rm=%d err=%.3f line-case\n", N, win, rm, e);
    return e;
}
static void gen(uint8_t *d, unsigned N, const double *amp, const double *cyc, const double *ph, unsigned nc, double dc)
{
    for (unsigned i = 0; i < N; i++) { double v = dc; for (unsigned c = 0; c < nc; c++) v += amp[c] * sin(2 * M_PI * cyc[c] * i / N + ph[c]); long q = lround(v) + 128; d[i] = (uint8_t)(q < 0 ? 0 : q > 255 ? 255 : q); }
}
int main(void)
{
    static uint8_t d[1024], d2[1024]; struct dsp_timing T; unsigned sizes[3] = { 256, 512, 1024 };
    dsp_timing_make(&T, DB_RAW, 0, 0, 7, 1024, 250000000ull, 1);
    CK(T.status == DT_OK_NOMINAL && T.period_ps == 4000 && !T.calibrated);
    for (unsigned si = 0; si < 3; si++) for (int win = 0; win < 2; win++) {
        unsigned N = sizes[si]; double a1[1] = { 100 }, c1[1] = { 16 }, p0[1] = { 0.3 };
        /* DC only */
        memset(d, 128 + 40, sizeof d); CK(cmp(d, N, win, 0, &T) < 5.0);
        CK(R.mag[0] > 40 * 256 * (win ? 0.5 : 1.0) - 3 && R.mag[0] < 40 * 256 * (win ? 0.5 : 1.0) + 3);          /* normalisation: DC bin = mean * coherent gain */
        CK(cmp(d, N, win, 1, &T) < 5.0); CK(R.mag[0] <= 2);                                                         /* DC removal */
        /* bin-centred sine: amplitude recovered through the coherent-gain correction */
        gen(d, N, a1, c1, p0, 1, 0); CK(cmp(d, N, win, 0, &T) < 5.0);
        CK(R.peak_bin == 16 && fabs((double)R.peak_amp_q8 / 256.0 - 100.0) < 1.0 && abs(R.peak_frac16) <= 1);
        /* non-bin-centred sine (16.37 cycles) */
        c1[0] = 16.37; gen(d, N, a1, c1, p0, 1, 0); CK(cmp(d, N, win, 0, &T) < 5.0);
        CK(R.peak_bin == 16 && fabs((R.peak_bin * 16 + R.peak_frac16) / 16.0 - 16.37) < (win ? 0.15 : 0.25));
        /* multiple components */
        { double am[3] = { 60, 35, 20 }, cy[3] = { 10, 33, 71 }, ph[3] = { 0, 1, 2 }; gen(d, N, am, cy, ph, 3, 5); CK(cmp(d, N, win, 0, &T) < 5.0); CK(R.peak_bin == 10); }
        /* near-zero / zero */
        memset(d, 128, sizeof d); CK(cmp(d, N, win, 0, &T) < 5.0); { unsigned z = 0; for (unsigned k = 0; k <= N / 2; k++) z |= R.mag[k]; CK(z == 0); } CK(R.peak_amp_q8 == 0);
        gen(d, N, (double[]){ 1 }, (double[]){ 20 }, (double[]){ 0 }, 1, 0); CK(cmp(d, N, win, 0, &T) < 5.0);
        /* clipping: counted, full-scale square-ish, still within reference */
        gen(d, N, (double[]){ 300 }, (double[]){ 8 }, (double[]){ 0 }, 1, 0); CK(cmp(d, N, win, 0, &T) < 8.0); CK(R.clip_lo > 0 && R.clip_hi > 0);
    }
    { /* worst-case fixed-point error summary printed for the report */ printf("info: max |mag error| over all reference cases = %.3f (1/256 code units)\n", maxerr_all); }
    /* rate: frequency of a bin-centred sine, nominal timing: fs = 250 MHz, N = 1024, k = 64 -> 15.625 MHz */
    { double a1[1] = { 90 }, c1[1] = { 64 }, p0[1] = { 0 }; gen(d, 1024, a1, c1, p0, 1, 0); dsp_timing_make(&T, DB_RAW, 0, 0, 7, 1024, 250000000ull, 1);
      CK(dsp_fft_run(&R, d, 1024, 1024, DW_HANN, DDC_KEEP, &T) == 0 && R.freq_valid && R.bin_hz_x1000 == 244140625ull / 1000 * 1000 + 0 + (R.bin_hz_x1000 - 244140625ull / 1000 * 1000));
      CK(R.bin_hz_x1000 == 244140625ull);                                                                                    /* 250e6/1024 = 244140.625 Hz in mHz */
      CK(llabs((long long)R.peak_f_mhz - 15625000000ll) < 300000000ll); }
    /* invalid timing refuses a frequency-calibrated spectrum but keeps the bin spectrum */
    { struct dsp_timing bad; unsigned reasons = 0;
      dsp_timing_make(&bad, DB_DISPLAY, 0, 0, 7, 1024, 250000000ull, 1); CK(bad.status == DT_ERR_BASIS && bad.period_ps == 0);
      dsp_timing_make(&bad, DB_RESAMPLED, 0, 0, 7, 1024, 250000000ull, 1); CK(bad.status == DT_ERR_BASIS);
      dsp_timing_make(&bad, DB_RAW, 1, 0, 7, 1024, 250000000ull, 1); CK(bad.status == DT_ERR_PARTIAL);
      dsp_timing_make(&bad, DB_RAW, 0, 1, 7, 1024, 250000000ull, 1); CK(bad.status == DT_ERR_ROLL);
      dsp_timing_make(&bad, DB_RAW, 0, 0, 7, 1024, 0, 1); CK(bad.status == DT_ERR_RATE);
      dsp_timing_make(&bad, DB_RAW, 0, 0, 7, 1024, 250000000ull, 3); CK(bad.status == DT_OK_UNSCALED && bad.period_ps == 0 && bad.param == 3);
      CK(dsp_fft_run(&R, d, 1024, 1024, DW_RECT, DDC_KEEP, &bad) == DF_OK && !R.freq_valid && R.peak_bin == 64);                       /* decimated record: bin spectrum yes, frequency no */
      { struct dsp_chan x = { d, 1024, 7, 1000000, 0, bad, 1 }, y = x; CK(dsp_math_check(&x, &y) == DM_OK); y.tim.param = 5; CK(dsp_math_check(&x, &y) == DM_ERR_TIMING); }
      dsp_timing_make(&bad, DB_RAW, 0, 0, 7, 0, 250000000ull, 1); CK(bad.status == DT_ERR_NODATA);
      CK(dsp_fft_run(&R, d, 1024, 1024, DW_RECT, DDC_KEEP, &bad) == DF_OK && !R.freq_valid && R.peak_f_mhz == 0 && R.bin_hz_x1000 == 0 && R.peak_bin == 64);
      CK(dsp_fft_run(&R, d, 1024, 1024, DW_RECT, DDC_KEEP, NULL) == DF_OK && !R.freq_valid); (void)reasons; }
    /* size / argument handling */
    CK(dsp_fft_fit(3000, 1024) == 1024 && dsp_fft_fit(700, 1024) == 512 && dsp_fft_fit(300, 512) == 256 && dsp_fft_fit(255, 256) == 0 && dsp_fft_fit(1000, 256) == 256);
    CK(dsp_fft_run(&R, d, 1024, 300, 0, 0, &T) == DF_ERR_SIZE && dsp_fft_run(&R, d, 100, 256, 0, 0, &T) == DF_ERR_NODATA && dsp_fft_run(&R, NULL, 256, 256, 0, 0, &T) == DF_ERR_ARG && dsp_fft_run(&R, d, 256, 256, 5, 0, &T) == DF_ERR_ARG);
    /* dB helper vs libm over a wide range */
    { double w = 0; for (uint32_t x = 1; x < 70000; x += (x < 300 ? 1 : 37)) { double e = fabs(dsp_db_q4(x) / 16.0 - 20 * log10((double)x)); if (e > w) w = e; } printf("info: dsp_db_q4 max error %.3f dB\n", w); CK(w < 0.15); CK(dsp_db_q4(0) == -1); }
    /* ---- math channels ---- */
    { struct dsp_chan a, b; int64_t v; unsigned fl; unsigned i;
      for (i = 0; i < 1024; i++) { d[i] = (uint8_t)(100 + (i % 50)); d2[i] = (uint8_t)(120 + (i % 30)); }
      dsp_timing_make(&T, DB_RAW, 0, 0, 9, 1024, 250000000ull, 1);
      a = (struct dsp_chan){ d, 1024, 9, 1000000, 0, T, 1 }; b = (struct dsp_chan){ d2, 1024, 9, 500000, 20000, T, 1 };
      CK(dsp_math_check(&a, &b) == DM_OK);
      for (i = 0; i < 1024; i += 13) {
          double va = ((int)d[i] - 128) * 40000.0, vb = ((int)d2[i] - 128) * 20000.0 - 20000.0;
          fl = 0; CK(dsp_math_value(DOP_ADD, &a, &b, i, &v, &fl) == 0 && v == (int64_t)(va + vb));
          CK(dsp_math_value(DOP_SUB12, &a, &b, i, &v, &fl) == 0 && v == (int64_t)(va - vb));
          CK(dsp_math_value(DOP_SUB21, &a, &b, i, &v, &fl) == 0 && v == (int64_t)(vb - va));
          CK(dsp_math_value(DOP_MUL, &a, &b, i, &v, &fl) == 0 && llabs(v - (int64_t)(va * vb / 1e6)) <= 1);
          if (vb != 0) { CK(dsp_math_value(DOP_DIV, &a, &b, i, &v, &fl) == 0 && llabs(v - (int64_t)(va * 1000 / vb)) <= 1); }
      }
      /* division by zero: vb == (code-128)*20000 - 20000 == 0  <=> code 129 */
      d2[5] = 129; fl = 0; CK(dsp_math_value(DOP_DIV, &a, &b, 5, &v, &fl) == 0 && (fl & DMF_DIV0)); { struct dsp_chan nb = b; nb.pos_uv = 10000; d2[6] = 128; fl = 0; (void)dsp_math_value(DOP_DIV, &a, &nb, 6, &v, &fl); } CK(!(fl & DMF_DIV0) && (fl & DMF_DIVNEAR));
      /* clipping flag and extreme range */
      d[7] = 255; fl = 0; CK(dsp_math_value(DOP_ADD, &a, &b, 7, &v, &fl) == 0 && (fl & DMF_CLIP)); d[8] = 0; fl = 0; CK(dsp_math_value(DOP_MUL, &a, &b, 8, &v, &fl) == 0 && (fl & DMF_CLIP));
      { struct dsp_chan big = a, bb = b; int64_t mx; big.vdiv_uv = 2000000000; bb.vdiv_uv = 2000000000; bb.pos_uv = 100000000LL; d[9] = 255; d2[9] = 0; fl = 0;
        CK(dsp_math_value(DOP_MUL, &big, &bb, 9, &mx, &fl) == 0 && mx < 0 && (fl & DMF_RANGE)); CK(dsp_math_value(DOP_DIV, &big, &bb, 9, &mx, &fl) == 0); }       /* no signed overflow / trap at the extremes */
      { struct dsp_chan tiny = b; unsigned f2 = 0; int64_t q; d2[10] = 129; tiny.pos_uv = 0; tiny.d = d2; d2[10] = 128; f2 = 0; CK(dsp_math_value(DOP_DIV, &a, &tiny, 10, &q, &f2) == 0 && (f2 & DMF_DIV0)); }
      /* incompatible records refused, nothing computed */
      { struct dsp_chan c = b; c.capture_id = 10; c.tim.capture_id = 10; CK(dsp_math_check(&a, &c) == DM_ERR_ID);
        c = b; c.n = 512; CK(dsp_math_check(&a, &c) == DM_ERR_LEN);
        c = b; c.tim.period_ps = 8000; CK(dsp_math_check(&a, &c) == DM_ERR_TIMING);
        c = b; c.tim.status = DT_ERR_BASIS; CK(dsp_math_check(&a, &c) == DM_ERR_TIMING);
        c = b; c.present = 0; CK(dsp_math_check(&a, &c) == DM_ERR_ABSENT);
        c = b; c.vdiv_uv = 0; CK(dsp_math_check(&a, &c) == DM_ERR_VDIV);
        c = b; CK(dsp_math_value(DOP_COUNT, &a, &c, 0, &v, &fl) == DM_ERR_OP && dsp_math_value(DOP_ADD, &a, &c, 5000, &v, &fl) == DM_ERR_OP); }
      CK(!strcmp(dsp_op_unit(DOP_ADD), "UV") && !strcmp(dsp_op_unit(DOP_MUL), "MV2") && !strcmp(dsp_op_unit(DOP_DIV), "MILLIRATIO") && !strcmp(dsp_op_name(DOP_SUB21), "B-A")); }
    printf("FW-DEV-03 DSP: %d checks, %d failures\n", checks, fails);
    return fails != 0;
}
