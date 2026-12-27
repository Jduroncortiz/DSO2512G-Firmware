#include "dsp.h"
static uint8_t da[3000], db[3000]; struct dsp_fft_res R; struct dsp_timing T; struct dsp_chan A, B; volatile int64_t sink; volatile unsigned flsink;
void bench_init(void) { for (unsigned i = 0; i < 3000; i++) { da[i] = (uint8_t)(128 + ((i * 37) % 90) - 45); db[i] = (uint8_t)(128 + ((i * 53) % 70) - 35); }
  dsp_timing_make(&T, DB_RAW, 0, 0, 1, 3000, 250000000ull, 1); A.d = da; A.n = 3000; A.capture_id = 1; A.vdiv_uv = 1000000; A.pos_uv = 0; A.tim = T; A.present = 1; B = A; B.d = db; B.vdiv_uv = 500000; }
int bench_fft(unsigned N, unsigned win, unsigned dc) { return dsp_fft_run(&R, da, 3000, N, win, dc, &T); }
int bench_math(unsigned op) { int64_t v; unsigned fl = 0; for (uint32_t i = 0; i < 3000; i++) { dsp_math_value((enum dsp_op)op, &A, &B, i, &v, &fl); sink = v; } flsink = fl; return 0; }
uint32_t bench_sum(void) { uint32_t s = 0; for (unsigned k = 0; k <= R.n / 2u; k++) s = s * 31u + R.mag[k]; return s ^ ((uint32_t)R.peak_bin << 16) ^ (uint32_t)(uint16_t)R.peak_frac16 ^ R.peak_amp_q8; }
uint32_t bench_msum(unsigned op) { int64_t v; unsigned fl = 0; uint32_t s = 0; for (uint32_t i = 0; i < 3000; i++) { dsp_math_value((enum dsp_op)op, &A, &B, i, &v, &fl); s = s * 31u + (uint32_t)v + (uint32_t)(v >> 32); } return s ^ fl; }
