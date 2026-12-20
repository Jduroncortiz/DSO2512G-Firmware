/* V10-R13: native waveform column pipeline, reconstructed from the stock display path (S) and verified against stock routines executed in the ARM model (H).
 * Stock display record (one per channel, 0x801B25C0 = CH-A, 0x801B2A76 = CH-B): +0 channel selector (0 = A), +4/+5 max/min row statistics, +6..+0x131 row_lo[300],
 * +0x132..+0x25D row_hi[300], +0x25E raw max[300], +0x38A raw min[300]; x is the absolute display column (s[0xE0]..s[0xE2], s[0xE2] < 300).
 * Sources of the raw max/min columns (stock chooses at 0x80012200 / 0x800222A0): s[0xEF]==0 && s[0xF4]==0 -> hardware envelope read-out 0x80011B34 (two passes of
 * 2 bytes/column: min then max); otherwise decimation of the fetched sample buffers 0x80007DF8 (point copy when <=1 sample/column, min/max envelope otherwise).
 * Post-processing, in this order: spike filter 0x8001237C (only when s[0xE2]-s[0xE0] >= 50), row conversion 0x8001204C (display row = 255 - code, envelope shrink, column continuity).
 * NOT reconstructed: flat-line animation 0x80011D7C (cosmetic), the LCD drawing routine that consumes the rows, the voltage/time axis scaling. Raw codes only: no volts.
 * No data is ever synthesised: every function reads caller-owned acquisition buffers and refuses (explicit error, outputs untouched) when the source is too short. */
#ifndef V10_WF_H
#define V10_WF_H
#include <stdint.h>
#define WF_COLS 300u
enum { WF_OK = 0, WF_ERR_RANGE = -80, WF_ERR_SPAN = -81, WF_ERR_FLOAT = -82, WF_ERR_ROLLSRC = -83 /* R14: roll step while stock source selection needs the ring-buffer fetch 0x8001331C, not implemented natively */ };
struct wf_win {
    uint16_t first, last;       /* s[0xE0], s[0xE2] */
    uint32_t fm_bits;           /* s[0xE4] IEEE-754 single: samples per display column */
    uint8_t  mode;              /* s[0]: 0 STOP (vertical offset applied to stored data), 1 RUN, 2 SINGLE */
    uint8_t  chb;               /* s[2]==1: channel B present in the sample-buffer path; s[2]!=0 selects the dual hardware-readout mapping */
    uint8_t  s1;                /* s[1] (5 selects the alternate single-channel pass by cal flag) */
    uint8_t  cal_pass_flag;     /* byte at RAM 0x801F1390 (stock reads it only when s[1]==5): nonzero -> pass 0 */
    int32_t  voff[2];           /* s[0x88] (A), s[0xC8] (B): STOP-mode vertical offset in codes */
};
struct wf_rec {
    uint8_t chan;               /* rec[0]: 0 = channel A, nonzero = B */
    uint8_t stat_max, stat_min; /* rec[4], rec[5] */
    uint8_t row_lo[WF_COLS];    /* rec[6+x]   = 255 - min' */
    uint8_t row_hi[WF_COLS];    /* rec[0x132+x] = 255 - max' */
    uint8_t rmax[WF_COLS], rmin[WF_COLS];
};
int  wf_valid_window(const struct wf_win *w);                                                              /* WF_OK or WF_ERR_RANGE (last<first or last>=300) */
int  wf_cols_from_buffer(const struct wf_win *w, const uint8_t *src, uint32_t n_valid, struct wf_rec *r);  /* 0x80007DF8, one channel */
int  wf_cols_from_maxmin(const struct wf_win *w, const uint8_t *pass0, const uint8_t *pass1, struct wf_rec *a, struct wf_rec *b);   /* 0x80011B34; passes hold 2*(last-first+1) bytes (min,max pairs) */
void wf_rows(const struct wf_win *w, struct wf_rec *r);                                                    /* 0x8001237C + 0x8001204C */
#endif
