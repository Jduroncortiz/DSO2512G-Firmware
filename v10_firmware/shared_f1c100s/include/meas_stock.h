/* V10-R15: stock measurement engine 0x80006AD4 (per-channel voltage statistics from the 300-column display buffer), reconstructed.
 * Evidence: R15 report section 5. Pure arithmetic (no hardware). Results are NOMINAL micro-volts: calibration gain s[0x7C]/s[0xBC] (per mille) and the
 * fixed divisors 1010/970 are stock; nothing here is physically validated. */
#ifndef MEAS_STOCK_H
#define MEAS_STOCK_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define MEAS_STOCK_N 300u
struct meas_stock_out {                  /* 64-bit fields of the stock result struct (0x801F1230 A / 0x801F1298 B, offsets in comments) */
    int64_t pp;                          /* +0x00 max - min, or 1 (clipped: stat_min < 6 or stat_max > 250) or 0 (span < 10 codes) */
    int64_t max, min, avg, rms;          /* +0x20, +0x28, +0x30, +0x38 (micro-volts, nominal) */
    int16_t raw_max, raw_min;            /* stock globals 0x8009E350+6/+8 (A) or +0xA/+0xC (B): max/min of (sample - 128) over the 300 samples */
};
/* buf: 300 samples; stat_max/stat_min: display record bytes rec[4]/rec[5]; vdiv_uv: s[0x4C] (A) / s[0x90] (B); pos_uv: s[0x58] or s[0x80] (A), s[0x98] or s[0xC0] (B) (run / stopped);
 * gain: s[0x7C] (A) / s[0xBC] (B) (per mille, 16 bit). */
void meas_stock_volts(const uint8_t *buf, uint8_t stat_max, uint8_t stat_min, int32_t vdiv_uv, int64_t pos_uv, uint16_t gain, struct meas_stock_out *o);
/* correctly rounded double square root of a 32-bit integer (stock 0x8001CC54 is fdlibm sqrt), as raw IEEE bits; exposed for the equivalence test */
uint64_t meas_sqrt_bits(uint32_t y);
/* general form: the stock engine loops n samples (caller frame [sp+0x508] at 0x80006AD4) and divides sum and sum-of-squares by n (not a constant 300; R15 correction) */
void meas_stock_volts_n(const uint8_t *buf, uint32_t n, uint8_t stat_max, uint8_t stat_min, int32_t vdiv_uv, int64_t pos_uv, uint16_t gain, struct meas_stock_out *o);

/* Stock 0x800061AC: TOP/BASE (histogram) levels. raw_max/raw_min: stock globals 0x8009E350+0xA/+0xC (B) or +6/+8 (A) (only the low byte is used, +0x80);
 * n = sample count (caller frame [sp+0x4B0]); results are the 64-bit fields at out+8 (top-base), +0x10 (top), +0x18 (base), micro-volts NOMINAL. */
struct meas_stock_tb { int64_t span, top, base; };
void meas_stock_topbase(const uint8_t *buf, uint32_t n, int16_t raw_max, int16_t raw_min, uint8_t stat_max, uint8_t stat_min,
                        int32_t vdiv_uv, int64_t pos_uv, uint16_t gain, struct meas_stock_tb *o);
/* Stock 0x800066C8: edge/run statistics -> T+/T-/period/frequency/duty. s1 = s[1] (mode, 4 selects a quarter-span hysteresis instead of an eighth),
 * tb_idx = s[0x14], tb = s[0x18] (64 bit), g14 = global 0x8009E350+0x14 (written by the stock fetch 0x80017634 path). Fields are raw stock units: t_hi/t_lo/period in the
 * stock time unit (see report: NOMINAL), freq = 1e18/period. pairs = global 0x8009E350+2 (A) / +4 (B). */
struct meas_stock_fq { int64_t t_hi, t_lo, period, freq; uint16_t duty_hi, duty_lo, pairs; };
void meas_stock_freq(const uint8_t *buf, uint32_t n, int16_t raw_max, int16_t raw_min, uint8_t stat_max, uint8_t stat_min,
                     uint8_t s1, uint8_t tb_idx, uint64_t tb, uint32_t g14, struct meas_stock_fq *o);
#ifdef __cplusplus
}
#endif
#endif
