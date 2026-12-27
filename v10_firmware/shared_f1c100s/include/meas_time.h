/* R14 measurement helpers. INDEPENDENT implementations (NOT stock arithmetic): the stock measurement engines (entry 0x80006AD4 -> 0x800066C8 -> 0x800061AC, results in the
 * 0x68-byte structs at 0x801F1230 (A) / 0x801F1298 (B)) are located but only their first accumulation loop is reconstructed (meas_acc.c).
 *  - nominal volts: per-code step = trunc(volts-per-division / 25) in micro-volts (stock 0x80006AD8 loop: s[0x90]/25, 25 codes per division; table 0x8002BD08 = 500 uV .. 10 V per division);
 *    voltage = (code-128) * step. Nominal = stock default scale; NOT physically validated. The calibration record only changes the analogue position DAC bias (fe_offset_value, S)
 *    and has no stock post-ADC correction, so the nominal value is the same for default and instrument calibration.
 *  - period/duty: mid-level crossings with hysteresis and linear interpolation on the captured samples; reported in SAMPLES (Q8) and per cent: no Hz without verified sample timing. */
#ifndef MEAS_TIME_H
#define MEAS_TIME_H
#include <stdint.h>
struct meas_nom { int64_t vmin_uv, vmax_uv, pp_uv, avg_uv, rms_uv, acrms_uv; uint8_t valid; };
int meas_nominal(int32_t vmin, int32_t vmax, int32_t sum, uint64_t sumsq, uint32_t n, int32_t vdiv_uv, struct meas_nom *o);   /* 0 ok, <0 range */
/* FW-DEV-01 (CAL-01 finding F4): the stock engine 0x80006AD4 measures V = step*(code-128) - pos (pos = s[0x58] run / s[0x80] stopped, A; s[0x98]/s[0xC0], B) for max/min/avg/rms, i.e. the
 * trace is referred to GROUND, not to the screen centre. meas_nominal() above omits pos (identical to meas_nominal_pos with pos_uv = 0); with a non-zero vertical position the fallback
 * readout was therefore wrong by exactly pos. meas_nominal_pos subtracts it: vmin/vmax/avg shifted by pos, pp and acrms unchanged, rms = sqrt(mean((step*v - pos)^2)) (exact 64-bit,
 * not a double). pos_uv = 0 reproduces meas_nominal bit for bit. Still NOMINAL (no per-mille gain, no probe ratio): physical accuracy is not claimed. */
int meas_nominal_pos(int32_t vmin, int32_t vmax, int32_t sum, uint64_t sumsq, uint32_t n, int32_t vdiv_uv, int64_t pos_uv, struct meas_nom *o);
struct meas_td { uint32_t period_q8; uint32_t duty_x10; uint32_t cycles; };    /* period in 1/256 sample, duty in 0.1 % */
#define MEAS_TD_NOSIG (-90)
#define MEAS_TD_NOCYCLE (-91)
int meas_period_duty(const uint8_t *d, uint32_t n, struct meas_td *o);
uint32_t meas_isqrt64(uint64_t v);
#endif
