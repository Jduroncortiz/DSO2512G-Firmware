/* FW-DEV-03 DSP: timing-validity contract, pointwise math channels, bounded fixed-point radix-2 FFT. Pure integer code, no stock data, no peripheral access.
 * Evidence level: host-verified against independent double references (tests/test_dsp_host.c). ARM execution cost is measured separately; nothing here is physically qualified.
 * Inputs are RAW session samples (uint8, code-128 = signed code, 25 codes/div) of ONE capture. Display max/min envelopes and resampled display columns are never inputs. */
#ifndef V10_DSP_H
#define V10_DSP_H
#include <stdint.h>
/* ---- timing contract ---- */
enum dsp_basis { DB_NONE = 0, DB_RAW = 1, DB_RESAMPLED = 2, DB_DISPLAY = 3 };
/* DT_OK_NOMINAL: raw, complete, contiguous, undecimated: absolute sample interval nominal (1e12/rate). DT_OK_UNSCALED (>0): raw, complete, contiguous, UNIFORM, but the read decimation (param > 1) has no verified
 * time meaning: pointwise alignment and bin-index spectra are valid, absolute time/frequency is NOT (period_ps = 0). Errors (<0): the record must not be used. */
enum dsp_tstat { DT_OK_NOMINAL = 0, DT_OK_UNSCALED = 1, DT_ERR_NODATA = -1, DT_ERR_BASIS = -2, DT_ERR_PARTIAL = -3, DT_ERR_ROLL = -4, DT_ERR_RATE = -5, DT_ERR_LEN = -7 };
struct dsp_timing {
    int8_t   status;          /* DT_OK_NOMINAL or an error: frequency-calibrated results are refused unless status == DT_OK_NOMINAL */
    uint8_t  calibrated;      /* 1 only if the rate was measured against a reference: never set by firmware today (nominal only) */
    uint32_t capture_id;      /* acq_capture.seq the samples belong to */
    uint32_t n;               /* contiguous uniformly sampled records */
    uint32_t param;           /* read decimation parameter of the capture (acq_capture.param): two records are pointwise-compatible only with equal param */
    uint64_t period_ps;       /* NOMINAL sample interval = 1e12 / s[0xD0] (Hz, INFERENCE I); 0 if not established */
};
/* Inputs: basis/partial/roll from the capture record, rate_hz = s[0xD0] low word, param = acq_capture.param (read decimation, reg 0x16 value). Only param==1, raw, complete, non-roll
 * records give DT_OK_NOMINAL; param>1 gives DT_OK_UNSCALED (decimation semantics are NOT established: no absolute time, bin-index spectra and alignment stay possible). */
void dsp_timing_make(struct dsp_timing *t, uint8_t basis, uint8_t partial, uint8_t roll, uint32_t capture_id, uint32_t n, uint64_t rate_hz, uint32_t param);
/* ---- channels and math ---- */
struct dsp_chan { const uint8_t *d; uint32_t n; uint32_t capture_id; int32_t vdiv_uv; int64_t pos_uv; struct dsp_timing tim; uint8_t present; };
enum dsp_op { DOP_ADD = 0, DOP_SUB12, DOP_SUB21, DOP_MUL, DOP_DIV, DOP_COUNT };
enum { DM_OK = 0, DM_ERR_ABSENT = -20, DM_ERR_ID = -21, DM_ERR_LEN = -22, DM_ERR_TIMING = -23, DM_ERR_VDIV = -24, DM_ERR_OP = -25 };
enum { DMF_CLIP = 1, DMF_DIV0 = 2, DMF_DIVNEAR = 4, DMF_RANGE = 8 };
/* units of dsp_math_value: ADD/SUB uV, MUL mV^2 (uV*uV/1e6), DIV milli-ratio (dimensionless x1000). Position-corrected volts: v = (code-128)*(vdiv/25) - pos (same definition as meas_nominal_pos). */
int  dsp_math_check(const struct dsp_chan *a, const struct dsp_chan *b);          /* DM_OK or the reason pairwise math is refused */
int  dsp_math_value(enum dsp_op op, const struct dsp_chan *a, const struct dsp_chan *b, uint32_t i, int64_t *out, unsigned *flags);   /* flags OR-ed; out undefined on DIV0 */
const char *dsp_op_name(enum dsp_op op);
const char *dsp_op_unit(enum dsp_op op);
/* ---- FFT ---- */
#define DSP_FFT_MAX 1024u
enum dsp_win { DW_RECT = 0, DW_HANN = 1 };
enum dsp_dc { DDC_KEEP = 0, DDC_REMOVE = 1 };
enum { DF_OK = 0, DF_ERR_ARG = -30, DF_ERR_SIZE = -31, DF_ERR_NODATA = -32 };
struct dsp_fft_res {
    int8_t   status; uint8_t win, dc; uint16_t n;                  /* n = transform size */
    uint8_t  freq_valid;                                           /* timing status == DT_OK_NOMINAL (nominal, NOT calibrated) */
    int8_t   tim_status; uint8_t calibrated; uint32_t capture_id;
    uint32_t clip_lo, clip_hi;                                     /* samples at code 0 / 255 inside the transform record */
    uint16_t peak_bin; int16_t peak_frac16;                        /* dominant non-DC bin and parabolic offset in 1/16 bin */
    uint32_t peak_amp_q8;                                          /* sine amplitude estimate in 1/256 code, window coherent gain corrected */
    uint64_t period_ps; uint64_t peak_f_mhz; uint64_t bin_hz_x1000;   /* nominal: valid only if freq_valid (milli-Hz) */
    uint16_t mag[DSP_FFT_MAX / 2 + 1];                             /* |X[k]| in 1/256 code, scaled 1/N (one-sided, NOT doubled); window NOT gain-corrected */
};
/* Largest allowed size <= n_avail: 1024/512/256; 0 if n_avail < 256. */
unsigned dsp_fft_fit(uint32_t n_avail, unsigned requested);
/* One transform of samples d[0..N-1] (contiguous raw record). Requires N in {256,512,1024} and n_avail >= N. Workspace is static (4 KiB), not re-entrant. */
int dsp_fft_run(struct dsp_fft_res *r, const uint8_t *d, uint32_t n_avail, unsigned N, unsigned win, unsigned dc, const struct dsp_timing *tim);
/* Amplitude helpers: code amplitude (1/256 code) -> uV using the step vdiv/25. */
int64_t dsp_q8_to_uv(uint32_t q8, int32_t vdiv_uv);
/* 20*log10(x) in 1/16 dB for x >= 1 (integer approximation, error < 0.1 dB); x==0 -> -1 (caller shows floor). */
int32_t dsp_db_q4(uint32_t x);
const char *dsp_err_name(int st);      /* protocol tokens for DM_/DF_ codes (OK, ABSENT, ID, LEN, TIMING, VDIV, OP, ARG, SIZE, NODATA) */
const char *dsp_tim_name(int st);      /* protocol tokens for DT_ codes (NOMINAL, NODATA, BASIS, PARTIAL, ROLL, RATE, DECIM, LEN) */
#endif
