/* FW-DEV-02: measurement architecture (small, additive; the stock-compatible engines are NOT replaced).
 *  A. stock-compatible algorithms ........ meas_stock.c / meas_acc.c (Unicorn-equivalent to 0x80006AD4 and friends); results exposed by #MEAS unchanged.
 *  B. independently designed native algorithms ... meas_native.c (this interface): mean/DC, min, max, pk-pk, total RMS, AC RMS on a retained RAW sample buffer.
 *  C. presentation and unit conversion ... meas_fmt.c (uV/ps/mHz text; no measurement logic).
 * The interface states what a result is about (capture identity, channel, sample representation and count, timing, voltage conversion, calibration status, basis) so that a consumer never
 * has to infer it, and distinguishes unavailable from zero (valid mask). All voltages are ADC-input-referred micro-volts; the probe ratio is NOT applied (consumer applies it once). */
#ifndef MEAS_IF_H
#define MEAS_IF_H
#include <stdint.h>
enum { MS_U8_OFF128 = 1 };                                    /* sample representation: unsigned byte, 128 = zero (stock 0x80006AD8) */
enum { MB_RAW = 1, MB_RESAMPLED = 2, MB_DISPLAY = 3 };        /* measurement basis */
enum { MC_DEFAULT = 0, MC_RECORD_UNVERIFIED = 1, MC_UNKNOWN = 2 };   /* calibration status; NOTHING here is physically validated */
enum { MV_MIN = 1, MV_MAX = 2, MV_PP = 4, MV_MEAN = 8, MV_DC = 16, MV_RMS = 32, MV_ACRMS = 64 };
enum { MIF_OK = 0, MIF_ERR_ARG = -1, MIF_ERR_EMPTY = -2, MIF_ERR_VDIV = -3, MIF_ERR_PARTIAL = -4, MIF_ERR_BASIS = -5, MIF_ERR_POS = -6, MIF_ERR_STALE = -7 };
struct meas_src {
    uint32_t capture_id, epoch;       /* identity: snapshot/acq sequence and settings epoch at capture */
    uint8_t channel, repr, basis, cal, partial, roll;
    const uint8_t *d; uint32_t n;     /* samples (repr) */
    uint64_t tb_ns, sample_period_ps; /* timing metadata; 0 = unknown (time quantities are never computed from it here) */
    int32_t vdiv_uv; int64_t pos_uv;  /* voltage conversion metadata (uV per division, ground offset) */
};
struct meas_res {
    uint32_t capture_id, epoch, n, n_clip_lo, n_clip_hi;
    uint8_t channel, basis, cal, clipped; uint16_t valid;
    int64_t min_uv, max_uv, pp_uv, mean_uv, dc_uv, rms_uv, acrms_uv;
};
/* B. returns MIF_OK or a negative reason; on error res->valid == 0 and no field is meaningful. Rules: n in 1..65535; vdiv > 0; roll-partial captures are refused (window not full);
 * only MB_RAW is computed here (resampled/display-derived columns are refused: the resampler's interpolation is not a measurement of the signal); clipped = any code 0 or 255 (values are then bounds).
 * mean_uv == dc_uv by definition (arithmetic mean of the stored window, no integer-period assumption); acrms needs n >= 2. */
int meas_native_compute(const struct meas_src *s, struct meas_res *r);
/* C. presentation (no logic): writes NUL-terminated text, returns characters written (<= 15 + sign). */
unsigned meas_fmt_uv(char *o, int64_t uv);     /* "1.234V" / "12.5mV" / "800uV" */
unsigned meas_fmt_ps(char *o, int64_t ps);     /* "1.5us" / "20ns" ... signed */
unsigned meas_fmt_mhz(char *o, int64_t mhz);   /* "1.000kHz" / "50.0Hz" */
#endif
