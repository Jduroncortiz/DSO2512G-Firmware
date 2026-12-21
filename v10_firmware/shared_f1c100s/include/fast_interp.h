/* V10-R23: native fast-timebase (s[0xEF]==1) acquisition processing, reconstructed from stock 0x8001331C (driver), 0x8001058C (trigger probe), 0x80010720 (ring fetch,
 * the s[0xEF]!=0 branch), 0x800064E0 (polyphase resampler) and 0x80010964 (column alignment). Evidence: S (full disassembly), R (this file), H (differential vs the stock
 * routines in the ARM model, tests/emu_diff_r23_interp.py). NOT hardware validated.
 * Representation (kept distinct, never mixed): RAW = bytes fetched from the FPGA ring (physical ADC codes, decimation parameter 1);
 * OUT = RESAMPLED display samples (up to 680 bytes per channel: 31-tap polyphase FIR output, NOT additional physical samples); COLS = the first 300 resampled bytes after
 * trigger alignment, which is what the stock column builder 0x80007DF8 reads (1 value per display column). Resampled values must never be exported as raw ADC samples.
 * The sinc coefficient table B is stock-derived data generated locally (tools/extract_interp_tab.py, not distributed); without it table-B timebases fail closed. */
#ifndef FAST_INTERP_H
#define FAST_INTERP_H
#include <stdint.h>
#define FI_OUT_MAX   680u     /* stock output limit 0x2A8 per channel */
#define FI_RAW_MAX   1024u
#define FI_COLS      300u
#define FI_TAPS      31u
#define FI_PHASES    25u
enum { FI_OK = 0, FI_ERR_ARG = -90, FI_ERR_FETCH = -91, FI_ERR_SHORT = -92, FI_ERR_TABLE = -93, FI_ERR_STOP = -94 };
struct fi_cfg {
    uint32_t ns;          /* s[0xF0] (ladder 200000,125000,100000,50000,40000,25000,20000,12500; other values use the stock fallback count 0x14B) */
    uint8_t  run;         /* s[0] != 0. s[0]==0 (SINGLE completion / stop while armed): the probe hysteresis uses level_stop (= s[0x136], stock 0x801B20B8+0x36), R24 */
    uint8_t  chb;         /* s[2] == 1 */
    uint8_t  trig_b;      /* s[0x40] != 0 */
    uint8_t  slope;       /* s[0x42] */
    int16_t  level;       /* s[0x48]: initial-side test of the probe (always) and, when running, the hysteresis centre */
    int16_t  level_stop;  /* s[0x136]: hysteresis centre when s[0]==0 (latched at the RUN->STOP / SINGLE key) */
    int32_t  head, size;  /* s[0x44], s[0x10] */
    int64_t  s38;         /* s[0x38..0x3F] */
    int64_t  tb64;        /* s[0x18..0x1F] */
    int64_t  rate;        /* s[0xD0..0xD7] */
    uint32_t clk;         /* RAM word 0x8009E2FC */
};
struct fi_state { uint32_t u, off4, adj0, frame; int32_t trig_idx; uint8_t trig_found; };   /* RAM 0x8009E340.. (+8 u, +4 off4/trigger index, +0 adj0, +0xC frame counter) */
struct fi_work { uint8_t rawa[FI_RAW_MAX], rawb[FI_RAW_MAX], outa[FI_OUT_MAX], outb[FI_OUT_MAX]; uint16_t nout[2], nraw; };
/* fetch(ctx, dst, start, count, chan): ONE transfer of `count` contiguous ring bytes (decimation parameter 1) from ring index `start`; chan = stock r3 flag. Returns 0 or an error. */
typedef int (*fi_fetch_fn)(void *ctx, uint8_t *dst, uint32_t start, uint32_t count, unsigned chan);
int  fi_geometry(uint32_t ns, uint32_t *u, uint32_t *base);                        /* 0x8001331C: u = 1e6/ns, base = table+0x1F (or 0x14B) */
int  fi_pick_table(const struct fi_cfg *c);                                       /* 0x800065xx: 0 = A (2-tap linear), 1 = B (31-tap sinc) */
int  fi_resample(const uint8_t *in, uint32_t n, uint32_t ns, int table, uint8_t *out, uint16_t *nout);   /* 0x800064E0 */
int  fi_run(const struct fi_cfg *c, struct fi_state *st, struct fi_work *w, fi_fetch_fn fetch, void *ctx);   /* whole 0x8001331C; on error outputs are not valid */
int  fi_table_b_present(void);
#endif
