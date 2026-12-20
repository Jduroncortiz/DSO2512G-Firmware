/* Accumulation loop of stock meas_amplitude body 0x80006AD8 (V2.0.5-III), channel-selector != 0 path (0x80006B34-0x80006BA8).
 * RECONSTRUCTED ONLY THE LOOP. The stock post-loop normalisation (0x80006BC8 onward: 64-bit divides by 0x800070D4 constant, writes into the
 * 0x4AE-byte result image) is NOT reconstructed (U), so this module yields raw accumulators, not display values. Samples are offset-binary
 * (value - 128, S). No volts: calibration (flash 0x2B1000) is U. */
#ifndef MEAS_ACC_H
#define MEAS_ACC_H
#include <stdint.h>
struct meas_acc {
    int32_t  sum;       /* sum of (b-128), 32-bit wrap as stock */
    int32_t  vmax;      /* seed -128 */
    int32_t  vmin;      /* seed +128 */
    uint64_t sumsq;     /* sum of (scaled(b-128) - offset)^2 mod 2^64 */
};
/* scale = trunc(s[0x90] / 25) (signed); offset = s[0xC0] if s[0]==0 else s[0x98] (64-bit signed). t = (int32)(scale*(b-128)) (32-bit multiply). */
void meas_accumulate(const uint8_t *d, uint32_t n, int32_t scale, int64_t offset, struct meas_acc *o);
int32_t meas_scale_from_s90(int32_t s90);
#endif
