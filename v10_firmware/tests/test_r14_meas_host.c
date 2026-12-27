/* R14 focused arithmetic checks for the INDEPENDENT nominal-voltage and period/duty helpers (meas_time.c). Inputs are mathematical test arrays, not instrument data. */
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include "meas_time.h"
static int fails, checks;
#define CK(c) do { checks++; if (!(c)) { fails++; if (fails < 12) printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); } } while (0)
static const int32_t VT[14] = { 500, 1000, 2000, 5000, 10000, 20000, 50000, 100000, 200000, 500000, 1000000, 2000000, 5000000, 10000000 };
int main(void)
{
    srand(14);
    for (int t = 0; t < 2000; t++) {                                   /* nominal conversion vs double reference */
        uint32_t n = 1 + (uint32_t)rand() % 600; uint8_t d[600]; int32_t mn = 128, mx = -128, sum = 0; uint64_t sq = 0; double fs = 0, fq = 0;
        int mode = rand() % 3;
        for (uint32_t i = 0; i < n; i++) { d[i] = mode == 0 ? (uint8_t)rand() : mode == 1 ? (uint8_t)(128 + 40 * sin(i * 0.3)) : (uint8_t)(rand() % 2 ? 200 : 20);
            int32_t v = (int32_t)d[i] - 128; sum += v; sq += (uint64_t)(int64_t)(v * v); if (v < mn) mn = v; if (v > mx) mx = v; fs += v; fq += (double)v * v; }
        int32_t vd = VT[rand() % 14]; struct meas_nom m; CK(meas_nominal(mn, mx, sum, sq, n, vd, &m) == 0);
        double st = vd / 25, mean = fs / n, rms = sqrt(fq / n), ac = sqrt(fq / n - mean * mean > 0 ? fq / n - mean * mean : 0);
        CK(m.vmin_uv == mn * (int64_t)st && m.vmax_uv == mx * (int64_t)st && m.pp_uv == (int64_t)(mx - mn) * (int64_t)st);
        CK(fabs((double)m.avg_uv - mean * st) <= st + 1 && fabs((double)m.rms_uv - rms * st) <= st + 1 && fabs((double)m.acrms_uv - ac * st) <= 1.5 * st + 1);
    }
    for (int t = 0; t < 3000; t++) {                                   /* FW-DEV-01: position-referred nominal vs double reference (V = step*code - pos) */
        uint32_t n = 1 + (uint32_t)rand() % 600; int32_t mn = 128, mx = -128, sum = 0; uint64_t sq = 0; double fs = 0, fq = 0;
        for (uint32_t i = 0; i < n; i++) { int32_t v = (int32_t)(rand() % 256) - 128; if (t % 3 == 1) v = (rand() % 2) ? 90 : -90; sum += v; sq += (uint64_t)(int64_t)(v * v); if (v < mn) mn = v; if (v > mx) mx = v; fs += v; fq += (double)v * v; }
        { int32_t vd = VT[rand() % 14]; int64_t lim = vd < 100000 ? 800000LL / (100000 / vd) : 800000LL * (vd / 100000), pos = (rand() % (2 * 25 + 1) - 25) * (vd / 25) * (lim / (vd / 25) / 25 ? 1 : 1);
          struct meas_nom m, m0; double st = vd / 25, mean = fs / n, rms;
          if (t % 5 == 0) pos = 0;
          rms = sqrt(fq / n * st * st - 2.0 * pos * st * mean + (double)pos * pos);
          CK(meas_nominal_pos(mn, mx, sum, sq, n, vd, pos, &m) == 0 && meas_nominal(mn, mx, sum, sq, n, vd, &m0) == 0);
          CK(m.vmin_uv == m0.vmin_uv - pos && m.vmax_uv == m0.vmax_uv - pos && m.avg_uv == m0.avg_uv - pos && m.pp_uv == m0.pp_uv && m.acrms_uv == m0.acrms_uv);
          CK(fabs((double)m.rms_uv - rms) <= st + 2.0);
          if (pos == 0) CK(m.rms_uv == m0.rms_uv); } }
    { struct meas_nom m; CK(meas_nominal_pos(0, 0, 0, 0, 1, 500, 100000001LL, &m) < 0); }
    { struct meas_nom m; CK(meas_nominal(0, 0, 0, 0, 1, 500, &m) == 0 && m.pp_uv == 0); CK(meas_nominal(0, 0, 0, 1, 0, 500, &m) < 0 && meas_nominal(0, 0, 0, 1, 1, 0, &m) < 0); }
    for (int t = 0; t < 600; t++) {                                    /* period/duty vs known synthetic waves */
        double P = 8 + (rand() % 2000) / 10.0, duty = 0.1 + (rand() % 80) / 100.0, ph = (rand() % 1000) / 1000.0 * P; uint8_t d[1500]; uint32_t n = 1500; int sq = rand() % 2;
        for (uint32_t i = 0; i < n; i++) { double x = fmod(i + ph, P) / P; d[i] = sq ? (x < duty ? 200 : 40) : (uint8_t)(120 + 80 * sin(2 * M_PI * x)); }
        struct meas_td o; int r = meas_period_duty(d, n, &o);
        if (n / P < 2.5) { CK(r == 0 || r == MEAS_TD_NOCYCLE); continue; }
        CK(r == 0);
        if (!r) { CK(fabs(o.period_q8 / 256.0 - P) <= 0.02 * P + 0.5); double want = sq ? duty : 0.5; CK(fabs(o.duty_x10 / 1000.0 - want) <= 0.04); }
    }
    { uint8_t flat[100]; for (int i = 0; i < 100; i++) flat[i] = 120; struct meas_td o; CK(meas_period_duty(flat, 100, &o) == MEAS_TD_NOSIG); CK(meas_period_duty(flat, 2, &o) == MEAS_TD_NOSIG);
      uint8_t step[100]; for (int i = 0; i < 100; i++) step[i] = i < 50 ? 20 : 220; CK(meas_period_duty(step, 100, &o) == MEAS_TD_NOCYCLE); }
    printf("R14 meas: %d checks, %d failures\n", checks, fails); return fails != 0;
}
