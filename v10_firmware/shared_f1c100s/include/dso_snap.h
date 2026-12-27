/* V10-R16: coherent capture snapshot contract. A snapshot is built ONLY from a capture whose every FPGA transfer succeeded (acq_session_capture returned 0), in one piece, and
 * is published atomically (slot index switch). Two slots: the acquisition side never writes the slot a USB reply is streaming from or a #FREEZE has pinned. Samples and
 * metadata of one snapshot always belong to the same capture. Nothing here synthesises data. */
#ifndef DSO_SNAP_H
#define DSO_SNAP_H
#include <stdint.h>
#include "meas_stock.h"
#define SNAP_MAX 3000u
#define SNAP_COLS 300u
struct dso_snap_meas { uint8_t valid, tim, tb_off;   /* R23: tb_off=1 -> top/base engine gated off by the item mask (stock tst mask,0x1808) */
     struct meas_stock_out v; struct meas_stock_tb tb; struct meas_stock_fq fq; };
struct dso_snap {
    uint32_t id;                    /* snapshot sequence (1,2,...): the host-visible capture identifier */
    uint32_t acq_seq;               /* acq_session capture sequence */
    uint32_t frames;                /* application frame counter at capture */
    uint32_t set_epoch;             /* settings epoch at capture (changes on every settings change except RUN/STOP, SINGLE, channel select) */
    uint32_t count;                 /* samples per channel buffer */
    uint8_t mask;                   /* bit0 = CH-A buffer present, bit1 = CH-B buffer present */
    uint8_t run, mode, chmode, tb_idx, a_vidx, b_vidx, a_cpl, b_cpl;
    uint8_t trig_src, trig_sweep, trig_slope, trig_lvl, sel, cal_state, timing, disp_ok;   /* timing: 0 unavailable, 1 nominal (window geometry inferred) */
    uint32_t a_vdiv_uv, b_vdiv_uv, g14;
    int64_t  a_pos_uv, b_pos_uv, hpos_ps; uint64_t tb_ns;
    uint8_t  trig_code;
    uint8_t  zoom, zoom_ok, ztb;     /* R23: zoom active (s[0x145]); zoom_ok = second-view rows valid for this capture; ztb = zoom timebase index s[0x144] */
    uint8_t  zstat_max[2], zstat_min[2], zrow_lo[2][SNAP_COLS], zrow_hi[2][SNAP_COLS];   /* second-view display record fields (stock records 0x801B2F2C / 0x801B33E2) */
    uint8_t  interp;                 /* R23: buffers/columns come from the fast-timebase RESAMPLER (s[0xEF]==1): display data, never raw ADC samples; raw export refused */
    uint8_t  probe[2];               /* R24: s[0x75]/s[0xB5] at capture time (0/1/2 = 1X/10X/100X); all exported voltage fields are ADC-input-referred, tip = ADC x ratio (applied by the reader exactly once) */
    uint32_t rec_param;              /* R1: read decimation of the capture (acq record param) */
    uint64_t rate_hz;                /* R1: s[0xD0] at capture time (the rate input of dsp_timing_make) */
    uint8_t  roll, partial;          /* R21: capture produced by the roll worker fetch; partial = roll window not yet full (timing unavailable) */
    struct dso_snap_meas m[2];
    uint8_t  stat_max[2], stat_min[2], row_lo[2][SNAP_COLS], row_hi[2][SNAP_COLS];       /* display records (same fields as the stock display record rec[4..5], rec[6+x], rec[0x132+x]) */
    uint8_t  a[SNAP_MAX], b[SNAP_MAX];
};
struct dso_snapctl { struct dso_snap slot[2]; int8_t latest, writing, streaming, pinned; uint32_t next_id, skipped; };
void dso_snap_init(struct dso_snapctl *c);
struct dso_snap *dso_snap_begin(struct dso_snapctl *c);   /* slot to fill (never the streaming/pinned one); NULL when none is free (counted in skipped); caller fills then commit/abort */
void dso_snap_commit(struct dso_snapctl *c);              /* publish: assigns id, latest = slot */
void dso_snap_abort(struct dso_snapctl *c);               /* discard a half-filled slot: the previous snapshot stays published */
const struct dso_snap *dso_snap_acquire(struct dso_snapctl *c);   /* lock the snapshot to export (pinned one if frozen, else latest); NULL if none */
void dso_snap_release(struct dso_snapctl *c);
int  dso_snap_freeze(struct dso_snapctl *c);              /* pin latest; 0 ok, -1 none */
void dso_snap_unfreeze(struct dso_snapctl *c);
#endif
