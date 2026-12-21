/* V10-R24: stock FPGA frequency-counter read-out 0x8000F3F0 (registers 0x0F bit 3, 0x18 "counter", 0x19 "timeCnt"), reconstructed from disassembly (R) and checked against the stock routine in
 * Unicorn (H, tests/emu_diff_r24_freq.py). The routine is called from the trigger-signal tracking code (0x80010198) only while running. Conversion is the stock 64-bit arithmetic:
 *   X = timeCnt * 800000 / counter ;  out = K / (X / d) * m  with (K, d, m) chosen by X (1e18 for X<1e8 .. 1e16), i.e. out ~ 1e18 / X in a stock-scaled fixed point.
 * The PHYSICAL UNIT of `out` (and the counter reference clock) is NOT established: the stock code prints counter, timeCnt and out/1000 only (debug strings). It is reported raw. */
#ifndef FREQ_CNT_H
#define FREQ_CNT_H
#include <stdint.h>
enum { FQ_BUSY = 0, FQ_VALID = 1, FQ_INVALID = 2 };       /* stock return values of 0x8000F3F0: 0 (reg 0x0F bit 3 set), 1 (valid), 2 (counter or timeCnt zero, or X == 0) */
int fq_convert(uint32_t counter, uint32_t timecnt, uint64_t *out);     /* returns FQ_VALID / FQ_INVALID; stock 64-bit wrap behaviour kept */
#endif
