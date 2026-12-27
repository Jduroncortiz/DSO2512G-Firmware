/* V10-R16: native command protocol over the CDC byte stream. Syntax and the R8.1 command subset (#VER #WAV2 #WAV3 #FREEZE #UNFREEZE #KEY) follow
 * docs/USB_COMMAND_REFERENCE.md; the native additions are listed in docs/V10_R16_REPORT.md. Everything is ASCII, LF-terminated replies. No memory/flash/FPGA/MMIO access
 * is exposed. Single context (main loop). Replies are streamed through a bounded transport: a slow host stalls only the reply, never the instrument. */
#ifndef DSO_PROTO_H
#define DSO_PROTO_H
#include <stdint.h>
#include "dso_snap.h"
#include "cursor.h"
#define DSO_LINE_MAX 96u
#define DSO_BUF 704u
enum dso_ctl_item { DSO_CTL_RUNSTOP = 0, DSO_CTL_TIMEBASE, DSO_CTL_CHMODE, DSO_CTL_A_RANGE, DSO_CTL_A_POS, DSO_CTL_A_CPL, DSO_CTL_B_RANGE, DSO_CTL_B_POS, DSO_CTL_B_CPL,
                    DSO_CTL_SINGLE, DSO_CTL_CHSEL, DSO_CTL_TRIG_SRC, DSO_CTL_TRIG_SWEEP, DSO_CTL_TRIG_SLOPE, DSO_CTL_LEVEL_MODE, DSO_CTL_H_POS, DSO_CTL_A_PROBE, DSO_CTL_B_PROBE, DSO_CTL_ZPAN, DSO_CTL_CUR_VIS, DSO_CTL_CUR_SEL, DSO_CTL_CUR_MOVE, DSO_CTL_CUR_CH, DSO_CTL_COUNT };   /* same order as app_ctl_item */
enum dso_ctl_res { DSO_RES_OK = 0, DSO_RES_LIMIT, DSO_RES_GATED, DSO_RES_REFUSED, DSO_RES_UNSUPPORTED };
/* FW-DEV-03 read-only math/FFT report (the controls are native-menu only; no USB control exists). "current" = the result belongs to the capture now held (cap_id), never a stale one. */
struct dso_dsp {
    uint8_t math_en, math_op, math_scale; int8_t math_pos, math_status; uint8_t math_current; uint32_t math_id, math_n, math_clip, math_div0, math_near, math_range; int64_t math_min, math_max, math_per_div;
    uint8_t fft_en, fft_ch, fft_size, fft_win, fft_dc, fft_current, fft_freq_valid, fft_cal; int8_t fft_status, fft_tim; uint16_t fft_n, peak_bin; int16_t peak_frac16;
    uint32_t fft_id, clip_lo, clip_hi, peak_amp_q8, fft_runs; int64_t peak_amp_uv; uint64_t period_ps, peak_f_mhz, bin_hz_x1000;
    uint8_t cap_valid; uint32_t cap_id;
    int8_t math_tim;          /* R1: timing status of the math inputs (DT_OK_NOMINAL, DT_OK_UNSCALED or an error); meaningful only when math_status == 0 */
};
struct dso_info {
    struct dso_dsp dsp;
    uint32_t boot_ms, key_last; uint8_t pk_req; uint32_t pk_short, pk_long;   /* R24 */
    uint8_t bat_valid, bat_raw, bat_bar, bat_low, autooff_due; uint32_t idle_s;   /* R18 read-only battery/idle model */
    uint8_t a_probe, b_probe, gen_en, gen_type, gen_out; int32_t gen_fault; uint32_t gen_freq01, gen_duty, gen_amp;   /* R17 read-only generator status (no remote control exists) */
    uint8_t phase;                  /* 0 boot, 1 no config, 2 run, 3 fault */
    uint8_t run, mode, chmode, sel, tb_idx, a_vidx, b_vidx, a_cpl, b_cpl, trig_src, trig_sweep, trig_slope, trig_lvl, fe_ready, cal_state, roll, link_ok;
    uint8_t zoom, ztb;   /* R23 zoom (s[0x145], s[0x144]) */
    uint8_t fq_state; uint32_t fq_cnt, fq_gate, fq_polls; uint64_t fq_raw;   /* R24: stock FPGA counter regs 0x18/0x19 read-out (state 0 busy, 1 valid, 2 invalid, 3 unavailable/not read); raw stock fixed-point value, unit UNKNOWN */
    struct cur_state cur; struct cur_geom cg; uint8_t cg_ok; uint8_t nav_avail; uint32_t nav_gen; uint8_t nav_stale; int64_t spos_ps;   /* FW-DEV-02: cursor state + geometry of the displayed trace (cg_ok = 0: no displayed trace / channel absent), stopped-view navigation counter and s[0x28] */
    uint8_t limit;    /* R24: s[0xEF]==2 (Limit): no display record is built (stock 0x800121F4 returns) */
    uint8_t interp;   /* R23: s[0xEF]==1 resampled display path active */
    uint8_t auto_st, auto_stage, auto_iter, auto_hold; uint32_t auto_runs; int32_t auto_err;   /* R22 read-only AUTO status (no remote activation) */
    int32_t last_err; uint32_t frames, faults, set_epoch, a_vdiv_uv, b_vdiv_uv; int32_t a_pos, b_pos; int64_t hpos_ps; uint64_t tb_ns;
};
struct dso_rec_info { int32_t err; uint32_t count, cap, open_n, slot; uint8_t open, tb_idx, chmode, ef, a_probe, b_probe; uint16_t win_first, win_last; };   /* R24 saved-record browser (read-only) */
struct dso_ops {
    void *ctx;
    void (*info)(void *ctx, struct dso_info *o);
    int  (*ctl)(void *ctx, unsigned item, int dir);        /* enum dso_ctl_res; same validated path as the physical controls */
    int  (*rec)(void *ctx, int n, struct dso_rec_info *o); /* R24: n >= 0 open record n for viewing, -1 status, -2 close; READ-ONLY (flash is never written); NULL = unsupported */
};
struct dso_tx {                                            /* byte transport (CDC) */
    void *ctx; uint32_t (*write)(void *, const uint8_t *, uint32_t); int (*rx)(void *); int (*up)(void *); uint32_t (*epoch)(void *);
};
struct dso_proto {
    const struct dso_ops *ops; struct dso_tx tx; struct dso_snapctl *snaps;
    char line[DSO_LINE_MAX + 1u]; uint32_t line_len; uint8_t overflow;
    char buf[DSO_BUF]; uint32_t blen, boff;                 /* text part of the current reply */
    const struct dso_snap *job; uint8_t kind; uint32_t body_pos, body_len; uint8_t n_grp, grp_src[3]; uint32_t grp_len[3];
    uint32_t seen_epoch, exp_seq, n_cmd, n_err, n_abort;
};
void dso_proto_init(struct dso_proto *p, const struct dso_ops *ops, const struct dso_tx *tx, struct dso_snapctl *snaps);
void dso_proto_service(struct dso_proto *p);               /* bounded: reads input while idle, streams the pending reply */
int  dso_parse_u32(const char *s, uint32_t *out);
#endif
