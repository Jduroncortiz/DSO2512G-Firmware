#include "dsp.h"
#include "dso_proto.h"
#include "meas_if.h"
enum { K_NONE = 0, K_TEXT, K_WAV3, K_WAV2 };
enum { S_A = 0, S_B, S_W2HDR, S_W2A, S_W2B, S_W2ZA, S_W2ZB };
struct w { char *p, *e; int ovf; };
static void wc(struct w *o, char c) { if (o->p < o->e) *o->p++ = c; else o->ovf = 1; }
static void ws(struct w *o, const char *s) { while (*s) wc(o, *s++); }
static void wu(struct w *o, uint64_t v) { char t[21]; int n = 0; do { t[n++] = (char)('0' + (unsigned)(v % 10u)); v /= 10u; } while (v); while (n) wc(o, t[--n]); }
static void wi(struct w *o, int64_t v) { if (v < 0) { wc(o, '-'); wu(o, (uint64_t)0 - (uint64_t)v); } else wu(o, (uint64_t)v); }
static void wk(struct w *o, const char *k, uint64_t v) { ws(o, k); wu(o, v); }
static void wki(struct w *o, const char *k, int64_t v) { ws(o, k); wi(o, v); }
static int eq(const char *a, const char *b) { for (; *a && *b; a++, b++) { char x = *a, y = *b; if (x >= 'a' && x <= 'z') x = (char)(x - 32); if (y >= 'a' && y <= 'z') y = (char)(y - 32); if (x != y) return 0; } return *a == *b; }
int dso_parse_u32(const char *s, uint32_t *out)       /* R8.1 gen3_parse_u32: decimal only, rejects empty / non-digit / overflow */
{
    uint32_t v = 0, n = 0;
    for (; *s; s++, n++) { uint32_t d; if (*s < '0' || *s > '9') return 0; d = (uint32_t)(*s - '0'); if (v > (0xFFFFFFFFu - d) / 10u) return 0; v = v * 10u + d; }
    *out = v; return n != 0;
}
void dso_proto_init(struct dso_proto *p, const struct dso_ops *ops, const struct dso_tx *tx, struct dso_snapctl *snaps)
{
    uint8_t *q = (uint8_t *)p; for (uint32_t i = 0; i < sizeof *p; i++) q[i] = 0;
    p->ops = ops; p->tx = *tx; p->snaps = snaps;
}
static void reset_state(struct dso_proto *p)
{
    if (p->job) { dso_snap_release(p->snaps); p->n_abort++; }
    p->job = 0; p->kind = K_NONE; p->blen = p->boff = 0; p->line_len = 0; p->overflow = 0;
}
static int busy(const struct dso_proto *p) { return p->kind != K_NONE; }
static void text_done(struct dso_proto *p, struct w *o) { if (o->ovf) { p->buf[0] = 0; const char *e = "#ERR,INTERNAL\n"; uint32_t i = 0; while (e[i]) { p->buf[i] = e[i]; i++; } p->blen = i; } else p->blen = (uint32_t)(o->p - p->buf); p->boff = 0; p->kind = K_TEXT; }
static void reply(struct dso_proto *p, const char *s) { struct w o = { p->buf, p->buf + DSO_BUF, 0 }; ws(&o, s); text_done(p, &o); }
static const char *state_name(const struct dso_info *in, const struct dso_snap *s, uint32_t latest_id) { return (in->run && in->set_epoch == s->set_epoch && s->id == latest_id && in->phase == 2 && (in->roll != 0) == (s->roll != 0)) ? "LIVE" : "RETAINED"; }
static uint8_t byte_at(const struct dso_snap *s, uint8_t src, uint32_t i, const struct dso_info *hi)
{
    switch (src) {
    case S_A: return i < s->count ? s->a[i] : s->b[i - s->count];   /* A then B back to back (merged group) */
    case S_B: return s->b[i];
    case S_W2HDR: return i == 0 ? s->run : (i == 2 ? (uint8_t)((s->mask & 2u) ? 1u : 0u) : 0u);        /* R8.1: byte 0 run state, byte 2 CH-B enable, rest 0 */
    case S_W2A: return i < SNAP_COLS ? s->row_lo[0][i] : s->row_hi[0][i - SNAP_COLS];
    case S_W2ZA: return i < SNAP_COLS ? s->zrow_lo[0][i] : s->zrow_hi[0][i - SNAP_COLS];
    case S_W2ZB: return i < SNAP_COLS ? s->zrow_lo[1][i] : s->zrow_hi[1][i - SNAP_COLS];
    default: (void)hi; return i < SNAP_COLS ? s->row_lo[1][i] : s->row_hi[1][i - SNAP_COLS];
    }
}
static char body_char(const struct dso_proto *p, uint32_t pos)
{
    static const char hx[] = "0123456789ABCDEF"; uint32_t g;
    for (g = 0; g < p->n_grp; g++) {
        uint32_t tl = 2u * p->grp_len[g];
        if (pos < tl) { uint8_t v = byte_at(p->job, p->grp_src[g], pos >> 1, 0); return hx[(pos & 1u) ? (v & 15u) : (v >> 4)]; }
        pos -= tl;
        if (g + 1 < p->n_grp) { if (pos == 0) return ','; pos--; }
    }
    return '\n';
}
static void begin_wave(struct dso_proto *p, const struct dso_snap *s, struct w *o, uint8_t kind)
{
    uint32_t total = 0, g;
    p->job = s; p->kind = kind; p->body_pos = 0;
    for (g = 0; g < p->n_grp; g++) total += 2u * p->grp_len[g] + (g ? 1u : 0u);
    p->body_len = total + 1u;
    p->blen = (uint32_t)(o->p - p->buf); p->boff = 0; (void)o;
}
static void cmd_wave3(struct dso_proto *p, const char *a1, const char *a2)
{
    uint32_t v; struct dso_info in; const struct dso_snap *s; struct w o = { p->buf, p->buf + DSO_BUF, 0 };
    if (!a1 || a2 || !dso_parse_u32(a1, &v)) { reply(p, "#ERR\n"); return; }
    if (v != 1u) { reply(p, "#ERR,UNSUPPORTED\n"); return; }
    p->ops->info(p->ops->ctx, &in);
    if (in.phase == 3) { reply(p, "#ERR,UNAVAILABLE,FAULT\n"); return; }
    if (in.roll) { reply(p, "#ERR,UNAVAILABLE,ROLL\n"); return; }
    if (!(s = dso_snap_acquire(p->snaps))) { reply(p, "#ERR,UNAVAILABLE,NODATA\n"); return; }
    if (s->interp) { dso_snap_release(p->snaps); reply(p, "#ERR,UNAVAILABLE,INTERPRAW\n"); return; }   /* R23: resampled display columns are never exported as raw ADC samples */
    if (s->roll) { dso_snap_release(p->snaps); reply(p, "#ERR,UNAVAILABLE,ROLLRAW\n"); return; }   /* R21: roll samples are not exported raw (ring-to-window alignment not validated) */
    if (s->count < 1u || s->count > SNAP_MAX) { dso_snap_release(p->snaps); reply(p, "#ERR,UNAVAILABLE,COUNT\n"); return; }
    p->exp_seq++;
    { const char *st = state_name(&in, s, p->snaps->next_id - 1u); int live = (st[0] == 'L');
      ws(&o, "#OK,WAV3,1,ENC=U8OFF128,MASK="); wc(&o, "0123456789ABCDEF"[s->mask & 15u]);
      wk(&o, ",CNT=", s->count); wk(&o, ",LEN=", s->count * ((s->mask & 2u) ? 2u : 1u)); wk(&o, ",RUN=", s->run); wk(&o, ",MODE=", s->mode);
      wk(&o, ",REF=", s->id); wk(&o, ",EXP=", p->exp_seq); wk(&o, ",LIVE=", live ? 1u : 0u); wk(&o, ",CAP=", s->acq_seq);
      ws(&o, ",SRC=SAMPLES,STATE="); ws(&o, st); wk(&o, ",AGE=", in.frames - s->frames);
      wk(&o, ",TBIDX=", s->tb_idx); wk(&o, ",TB_NS=", s->tb_ns); wk(&o, ",VDIV_A_UV=", s->a_vdiv_uv); wk(&o, ",VDIV_B_UV=", s->b_vdiv_uv);
      wk(&o, ",TRIG=", s->trig_src); wk(&o, "/", s->trig_slope); wk(&o, "/", s->trig_sweep); wk(&o, "/", s->trig_lvl);
      ws(&o, s->cal_state == 1 ? ",CAL=REC-UNVERIFIED" : ",CAL=STOCKDEFAULT");
      { struct dsp_timing t; dsp_timing_make(&t, DB_RAW, s->partial, s->roll, s->id, s->count, s->rate_hz, s->rec_param);
        if (t.status == DT_OK_NOMINAL) { ws(&o, ",TIMING=NOMINAL"); wk(&o, ",DT_PS=", t.period_ps); }
        else { ws(&o, t.status == DT_OK_UNSCALED ? ",TIMING=UNSCALED" : ",TIMING=NA"); ws(&o, ",DT_PS=NA"); }
        wk(&o, ",DEC=", s->rec_param); wk(&o, ",RATE_HZ=", s->rate_hz);
        /* legacy window-geometry inference (R15), NOT a validated sample interval: kept under a distinct name */
        if (s->timing && s->g14) wk(&o, ",DT_INF_PS=", (s->tb_ns * 1000000ull) / s->g14); else ws(&o, ",DT_INF_PS=NA"); }
      ws(&o, ",DATA="); }
    p->n_grp = 0; p->grp_src[p->n_grp] = S_A; p->grp_len[p->n_grp++] = s->count;
    if (s->mask & 2u) { p->grp_src[p->n_grp] = S_B; p->grp_len[p->n_grp++] = s->count; }
    if (o.ovf) { dso_snap_release(p->snaps); reply(p, "#ERR,INTERNAL\n"); return; }
    /* WAV3 R8.1 layout has the two buffers back to back without a comma: merge into one hex group */
    if (p->n_grp == 2) { p->n_grp = 1; p->grp_len[0] = s->count * 2u; }
    begin_wave(p, s, &o, K_WAV3);
}
static void cmd_wave2(struct dso_proto *p, const char *a1, const char *a2)
{
    uint32_t v; const struct dso_snap *s; struct dso_info in; struct w o = { p->buf, p->buf + DSO_BUF, 0 };
    if (!a1 || a2 || !dso_parse_u32(a1, &v)) { reply(p, "#ERR\n"); return; }
    if (v != 1u && v != 2u) { reply(p, "#ERR,UNSUPPORTED\n"); return; }
    p->ops->info(p->ops->ctx, &in);
    if (in.phase == 3) { reply(p, "#ERR,UNAVAILABLE,FAULT\n"); return; }
    if (!(s = dso_snap_acquire(p->snaps))) { reply(p, "#ERR,UNAVAILABLE,NODATA\n"); return; }
    if (v == 2u && !s->zoom_ok) { dso_snap_release(p->snaps); reply(p, "#ERR,UNAVAILABLE,NOZOOM\n"); return; }   /* R23: WAV2,2 = zoom second view (display rows only) */
    if (in.roll && !s->roll) { dso_snap_release(p->snaps); reply(p, "#ERR,UNAVAILABLE,ROLL\n"); return; }   /* R21: while rolling only a roll capture may be exported (never a pre-roll one) */
    if (!s->disp_ok) { dso_snap_release(p->snaps); reply(p, "#ERR,UNAVAILABLE,NODISPLAY\n"); return; }
    ws(&o, "#OK,");
    p->n_grp = 0; p->grp_src[0] = S_W2HDR; p->grp_len[0] = 320; p->grp_src[1] = v == 2u ? S_W2ZA : S_W2A; p->grp_len[1] = 2u * SNAP_COLS; p->n_grp = 2;
    if (s->mask & 2u) { p->grp_src[2] = v == 2u ? S_W2ZB : S_W2B; p->grp_len[2] = 2u * SNAP_COLS; p->n_grp = 3; }
    p->exp_seq++; begin_wave(p, s, &o, K_WAV2);
}
static void cmd_meas(struct dso_proto *p, const char *a1)
{
    struct dso_info in; const struct dso_snap *s; struct w o = { p->buf, p->buf + DSO_BUF, 0 }; unsigned ch = 0; const struct dso_snap_meas *m;
    if (a1) { if (eq(a1, "A")) ch = 0; else if (eq(a1, "B")) ch = 1; else { reply(p, "#ERR\n"); return; } }
    p->ops->info(p->ops->ctx, &in);
    if (in.phase == 3) { reply(p, "#ERR,UNAVAILABLE,FAULT\n"); return; }
    if (!(s = dso_snap_acquire(p->snaps))) { reply(p, "#ERR,UNAVAILABLE,NODATA\n"); return; }
    if (in.roll && !s->roll) { dso_snap_release(p->snaps); reply(p, "#ERR,UNAVAILABLE,ROLL\n"); return; }
    if (!(s->mask & (1u << ch))) { dso_snap_release(p->snaps); reply(p, "#ERR,UNAVAILABLE,NOCH\n"); return; }
    m = &s->m[ch];
    ws(&o, "#OK,MEAS,"); wc(&o, ch ? 'B' : 'A'); wk(&o, ",CAP=", s->acq_seq); ws(&o, ",STATE="); ws(&o, state_name(&in, s, p->snaps->next_id - 1u)); wk(&o, ",ROLL=", s->roll ? 1u : 0u); wk(&o, ",PARTIAL=", s->partial ? 1u : 0u);
    ws(&o, ",SRC=STOCKENGINE,UNIT=UV,SCALE=NOMINAL,REF=ADC"); wk(&o, ",PROBE_X=", s->probe[ch] == 1 ? 10u : s->probe[ch] == 2 ? 100u : 1u);       /* R24: values are ADC-input-referred; probe-tip value = value x PROBE_X (not pre-applied) */ if (s->interp) ws(&o, ",BASIS=RESAMPLED"); ws(&o, s->cal_state == 1 ? ",CAL=REC-UNVERIFIED" : ",CAL=STOCKDEFAULT"); wk(&o, ",VALID=", m->valid ? 1u : 0u);
    if (m->valid) {
        wki(&o, ",PP=", m->v.pp); wki(&o, ",MAX=", m->v.max); wki(&o, ",MIN=", m->v.min); wki(&o, ",AVG=", m->v.avg); wki(&o, ",RMS=", m->v.rms); if (m->tb_off) ws(&o, ",TOP=NA,BASE=NA"); else { wki(&o, ",TOP=", m->tb.top); wki(&o, ",BASE=", m->tb.base); }   /* R23: item mask gates the top/base engine */
        if (m->tim) { ws(&o, ",TIMING=NOMINAL"); wki(&o, ",FREQ_UHZ=", m->fq.freq); wki(&o, ",PER_PS=", m->fq.period); wki(&o, ",THI_PS=", m->fq.t_hi); wki(&o, ",TLO_PS=", m->fq.t_lo); wk(&o, ",DUTY_PM=", m->fq.duty_hi); wk(&o, ",PAIRS=", m->fq.pairs); }
        else ws(&o, ",TIMING=NA");
    }
    ws(&o, "\n"); dso_snap_release(p->snaps); text_done(p, &o);
}
static void cmd_cur(struct dso_proto *p)
{
    struct dso_info in; struct cur_out q; struct w o = { p->buf, p->buf + DSO_BUF, 0 }; static const char *const vn[4] = { "OFF", "V", "T", "VT" }, *const sn[4] = { "V1", "V2", "T1", "T2" };
    p->ops->info(p->ops->ctx, &in);
    ws(&o, "#OK,CUR,VIS="); ws(&o, vn[in.cur.vis & 3u]); ws(&o, ",CH="); wc(&o, in.cur.ch ? 'B' : 'A'); ws(&o, ",SEL="); ws(&o, sn[in.cur.sel & 3u]);
    wk(&o, ",V1=", in.cur.v[0]); wk(&o, ",V2=", in.cur.v[1]); wk(&o, ",T1=", in.cur.t[0]); wk(&o, ",T2=", in.cur.t[1]);
    { static const char *const nn[8] = { "YES", "LIVE", "NODATA", "STALE", "RESAMPLED", "NORMALSAMPLE", "ROLL", "LIMIT" }; ws(&o, ",NAVAIL="); ws(&o, nn[in.nav_avail & 7u]); }
    wk(&o, ",NAV=", in.nav_gen); wki(&o, ",SPOS_PS=", in.spos_ps);
    ws(&o, ",BASIS=DISPLAY,SCALE=NOMINAL,REF=ADC,TREF=SCREENCENTRE");
    if (!in.cg_ok || cursor_eval(&in.cur, &in.cg, &q)) { ws(&o, ",V=NA,T=NA\n"); text_done(p, &o); return; }
    wk(&o, ",PROBE_X=", in.cg.probe_x);
    if (q.v_ok) { wki(&o, ",V1_UV=", q.v_in_uv[0]); wki(&o, ",V2_UV=", q.v_in_uv[1]); wki(&o, ",DV_UV=", q.dv_in_uv); } else ws(&o, ",V=NA");
    if (q.t_ok) { wki(&o, ",T1_PS=", q.t_ps[0]); wki(&o, ",T2_PS=", q.t_ps[1]); wki(&o, ",DT_PS=", q.dt_ps); if (q.inv_ok) wki(&o, ",INV_MHZ=", q.inv_mhz); else ws(&o, ",INV_MHZ=NA"); ws(&o, ",TIMING=NOMINAL"); } else ws(&o, ",T=NA,TIMING=NA");
    ws(&o, "\n"); text_done(p, &o);
}
static void cmd_math(struct dso_proto *p)
{
    struct dso_info in; struct w o = { p->buf, p->buf + DSO_BUF, 0 }; const struct dso_dsp *d;
    static const char *const on[DOP_COUNT] = { "ADD", "SUB12", "SUB21", "MUL", "DIV" };
    p->ops->info(p->ops->ctx, &in); d = &in.dsp; if (d->math_op >= DOP_COUNT) { reply(p, "#ERR\n"); return; }
    ws(&o, "#OK,MATH,EN="); wc(&o, d->math_en ? '1' : '0'); ws(&o, ",OP="); ws(&o, on[d->math_op]); ws(&o, ",UNIT="); ws(&o, dsp_op_unit((enum dsp_op)d->math_op));
    ws(&o, ",STATUS="); ws(&o, d->math_en ? dsp_err_name(d->math_status) : "OFF"); wk(&o, ",CAP=", d->cap_valid ? d->cap_id : 0u); wk(&o, ",CAPVALID=", d->cap_valid);
    wk(&o, ",SCALE_IDX=", d->math_scale); wki(&o, ",PER_DIV=", d->math_per_div); wki(&o, ",POS_HALFDIV=", d->math_pos);
    if (d->math_en && d->math_status == 0 && d->math_current) {
        wk(&o, ",RESULT_ID=", d->math_id); wk(&o, ",N=", d->math_n); wki(&o, ",MIN=", d->math_min); wki(&o, ",MAX=", d->math_max);
        wk(&o, ",CLIP=", d->math_clip); wk(&o, ",DIV0=", d->math_div0); wk(&o, ",DIVNEAR=", d->math_near); wk(&o, ",RANGE=", d->math_range);
    } else ws(&o, ",RESULT=NA");
    ws(&o, ",TIMING="); ws(&o, !(d->math_en && d->math_status == 0) ? "NA" : d->math_tim == DT_OK_NOMINAL ? "NOMINAL" : d->math_tim == DT_OK_UNSCALED ? "UNSCALED" : "NA");
    ws(&o, ",BASIS=RAW,REF=TIP,SCALE=NOMINAL,ENVELOPE=NEVER\n"); text_done(p, &o);
}
static void cmd_fft(struct dso_proto *p)
{
    struct dso_info in; struct w o = { p->buf, p->buf + DSO_BUF, 0 }; const struct dso_dsp *d;
    p->ops->info(p->ops->ctx, &in); d = &in.dsp;
    ws(&o, "#OK,FFT,EN="); wc(&o, d->fft_en ? '1' : '0'); ws(&o, ",CH="); wc(&o, d->fft_ch ? 'B' : 'A'); wk(&o, ",SIZE=", 256u << (d->fft_size & 3u)); ws(&o, ",WIN="); ws(&o, d->fft_win ? "HANN" : "RECT");
    ws(&o, ",DC="); ws(&o, d->fft_dc ? "REMOVE" : "KEEP"); ws(&o, ",STATUS="); ws(&o, d->fft_en ? dsp_err_name(d->fft_status) : "OFF"); wk(&o, ",CAP=", d->cap_valid ? d->cap_id : 0u); wk(&o, ",CAPVALID=", d->cap_valid);
    if (d->fft_en && d->fft_status == 0 && d->fft_n) {
        wk(&o, ",RESULT_ID=", d->fft_id); wk(&o, ",CURRENT=", d->fft_current); wk(&o, ",N=", d->fft_n); wk(&o, ",CLIP_LO=", d->clip_lo); wk(&o, ",CLIP_HI=", d->clip_hi);
        wk(&o, ",PEAK_BIN=", d->peak_bin); wki(&o, ",PEAK_FRAC16=", d->peak_frac16); wk(&o, ",PEAK_AMP_Q8=", d->peak_amp_q8); wki(&o, ",PEAK_AMP_UV=", d->peak_amp_uv); wk(&o, ",RUNS=", d->fft_runs);
        if (d->fft_freq_valid) { ws(&o, ",FREQ=NOMINAL"); wki(&o, ",PERIOD_PS=", (int64_t)d->period_ps);
            /* R1 unit contract: BIN_MILLIHZ / PEAK_MILLIHZ are milli-Hz (1e15/(period_ps*N), (Hz x 1000)). BIN_MHZ / PEAK_MHZ are the legacy names for the SAME values (misnamed: they are milli-Hz, not MHz) */
            wki(&o, ",BIN_MILLIHZ=", (int64_t)d->bin_hz_x1000); wki(&o, ",PEAK_MILLIHZ=", (int64_t)d->peak_f_mhz);
            wki(&o, ",BIN_MHZ=", (int64_t)d->bin_hz_x1000); wki(&o, ",PEAK_MHZ=", (int64_t)d->peak_f_mhz); }
        else { ws(&o, ",FREQ=NA,TIM="); ws(&o, dsp_tim_name(d->fft_tim)); }
    } else ws(&o, ",RESULT=NA");
    ws(&o, ",BASIS=RAW,AMP=NOMINAL,CAL=NONE,WINDOW_GAIN=CORRECTED,ENVELOPE=NEVER\n"); text_done(p, &o);
}
static void cmd_measx(struct dso_proto *p, const char *a1)
{
    struct dso_info in; const struct dso_snap *s; struct meas_src ms; struct meas_res mr; struct w o = { p->buf, p->buf + DSO_BUF, 0 }; unsigned ch = 0; int rc;
    if (a1) { if (eq(a1, "A")) ch = 0; else if (eq(a1, "B")) ch = 1; else { reply(p, "#ERR\n"); return; } }
    p->ops->info(p->ops->ctx, &in);
    if (in.phase == 3) { reply(p, "#ERR,UNAVAILABLE,FAULT\n"); return; }
    if (!(s = dso_snap_acquire(p->snaps))) { reply(p, "#ERR,UNAVAILABLE,NODATA\n"); return; }
    if (!(s->mask & (1u << ch))) { dso_snap_release(p->snaps); reply(p, "#ERR,UNAVAILABLE,NOCH\n"); return; }
    ms.capture_id = s->acq_seq; ms.epoch = s->set_epoch; ms.channel = (uint8_t)ch; ms.repr = MS_U8_OFF128; ms.basis = s->interp ? MB_RESAMPLED : MB_RAW; ms.cal = s->cal_state == 1 ? MC_RECORD_UNVERIFIED : MC_DEFAULT;
    ms.partial = s->partial; ms.roll = s->roll; ms.d = ch ? s->b : s->a; ms.n = s->count; ms.tb_ns = s->tb_ns; ms.sample_period_ps = 0; ms.vdiv_uv = (int32_t)(ch ? s->b_vdiv_uv : s->a_vdiv_uv); ms.pos_uv = ch ? s->b_pos_uv : s->a_pos_uv;
    rc = meas_native_compute(&ms, &mr);
    if (rc) { dso_snap_release(p->snaps); reply(p, rc == MIF_ERR_BASIS ? "#ERR,UNAVAILABLE,BASIS\n" : rc == MIF_ERR_PARTIAL ? "#ERR,UNAVAILABLE,PARTIAL\n" : rc == MIF_ERR_EMPTY ? "#ERR,UNAVAILABLE,EMPTY\n" : "#ERR,UNAVAILABLE,VDIV\n"); return; }
    ws(&o, "#OK,MEASX,"); wc(&o, ch ? 'B' : 'A'); wk(&o, ",ID=", s->id); wk(&o, ",CAP=", s->acq_seq); wk(&o, ",EPOCH=", s->set_epoch); wk(&o, ",N=", mr.n); ws(&o, ",REPR=U8OFF128,BASIS=RAW,SRC=NATIVE,UNIT=UV,SCALE=NOMINAL,REF=ADC");
    wk(&o, ",PROBE_X=", s->probe[ch] == 1 ? 10u : s->probe[ch] == 2 ? 100u : 1u); ws(&o, s->cal_state == 1 ? ",CAL=REC-UNVERIFIED" : ",CAL=STOCKDEFAULT");
    ws(&o, mr.clipped ? ",CLIP=1" : ",CLIP=0"); wk(&o, ",CLIP_LO=", mr.n_clip_lo); wk(&o, ",CLIP_HI=", mr.n_clip_hi);
    wki(&o, ",MIN=", mr.min_uv); wki(&o, ",MAX=", mr.max_uv); wki(&o, ",PP=", mr.pp_uv); wki(&o, ",MEAN=", mr.mean_uv); wki(&o, ",DC=", mr.dc_uv); wki(&o, ",RMS=", mr.rms_uv);
    if (mr.valid & MV_ACRMS) wki(&o, ",ACRMS=", mr.acrms_uv); else ws(&o, ",ACRMS=NA");
    wk(&o, ",NAV_STALE=", in.nav_stale); ws(&o, "\n"); dso_snap_release(p->snaps); text_done(p, &o);
}
static void cmd_set(struct dso_proto *p)
{
    struct dso_info in; struct w o = { p->buf, p->buf + DSO_BUF, 0 };
    p->ops->info(p->ops->ctx, &in);
    ws(&o, "#OK,SET,PHASE="); ws(&o, in.phase == 2 ? "RUN" : in.phase == 3 ? "FAULT" : in.phase == 1 ? "NOCONFIG" : "BOOT");
    wk(&o, ",RUN=", in.run); wk(&o, ",MODE=", in.mode); wk(&o, ",CHMODE=", in.chmode); wk(&o, ",SEL=", in.sel); wk(&o, ",TBIDX=", in.tb_idx); wk(&o, ",TB_NS=", in.tb_ns);
    wk(&o, ",A_VIDX=", in.a_vidx); wk(&o, ",A_VDIV_UV=", in.a_vdiv_uv); wki(&o, ",A_POS=", in.a_pos); wk(&o, ",A_CPL=", in.a_cpl);
    wk(&o, ",B_VIDX=", in.b_vidx); wk(&o, ",B_VDIV_UV=", in.b_vdiv_uv); wki(&o, ",B_POS=", in.b_pos); wk(&o, ",B_CPL=", in.b_cpl);
    wk(&o, ",TRIG_SRC=", in.trig_src); wk(&o, ",TRIG_SWEEP=", in.trig_sweep); wk(&o, ",TRIG_SLOPE=", in.trig_slope); wk(&o, ",TRIG_LVL=", in.trig_lvl); wki(&o, ",HPOS_PS=", in.hpos_ps);
    wk(&o, ",A_PROBE=", in.a_probe); wk(&o, ",B_PROBE=", in.b_probe); wk(&o, ",A_PROBE_X=", in.a_probe == 1 ? 10u : in.a_probe == 2 ? 100u : 1u); wk(&o, ",B_PROBE_X=", in.b_probe == 1 ? 10u : in.b_probe == 2 ? 100u : 1u); ws(&o, ",VDIV_REF=ADC");   /* 0/1/2 = 1X/10X/100X; A_VDIV_UV and all samples stay ADC-referred (not probe-tip), multiply by the ratio for tip values */
    ws(&o, "\n"); text_done(p, &o);
}
static void cmd_status(struct dso_proto *p)
{
    struct dso_info in; struct w o = { p->buf, p->buf + DSO_BUF, 0 }; uint32_t id = p->snaps->latest >= 0 ? p->snaps->slot[p->snaps->latest].id : 0;
    p->ops->info(p->ops->ctx, &in);
    ws(&o, "#OK,STATUS,PHASE="); ws(&o, in.phase == 2 ? "RUN" : in.phase == 3 ? "FAULT" : in.phase == 1 ? "NOCONFIG" : "BOOT");
    wk(&o, ",RUN=", in.run); wk(&o, ",FE=", in.fe_ready); wki(&o, ",ERR=", in.last_err); wk(&o, ",FRAMES=", in.frames); wk(&o, ",FAULTS=", in.faults);
    wk(&o, ",SNAP=", id); wk(&o, ",FROZEN=", p->snaps->pinned >= 0 ? 1u : 0u); wk(&o, ",ROLL=", in.roll); wk(&o, ",LINK=", in.link_ok); wk(&o, ",BAT=", in.bat_valid ? in.bat_bar : 0u); wk(&o, ",BATLOW=", in.bat_low); wk(&o, ",AUTOOFF=", in.autooff_due); if (in.interp) ws(&o, ",INTERP=1"); if (in.limit) ws(&o, ",LIMIT=1"); wk(&o, ",BOOT=", in.boot_ms); wk(&o, ",KEYLAST=", in.key_last); wk(&o, ",PWRKEY_SHORT=", in.pk_short); wk(&o, ",PWRKEY_LONG=", in.pk_long); wk(&o, ",SHUTDOWN_REQ=", in.pk_req); ws(&o, ",SHUTDOWN_EXEC=0"); if (in.zoom) { wk(&o, ",ZOOM=1,ZTB=", in.ztb); } ws(&o, "\n"); text_done(p, &o);
}
static void cmd_auto(struct dso_proto *p)
{
    static const char *const ST[] = { "IDLE", "REQUESTED", "RUNNING", "DONE", "NOSIGNAL", "CANCELLED", "TIMEOUT", "FAILED", "REFUSED" };
    static const char *const SG[] = { "VERT_A", "VERT_B", "TB_A", "TB_B", "FINISH", "HOLD" };
    struct dso_info in; struct w o = { p->buf, p->buf + DSO_BUF, 0 }; p->ops->info(p->ops->ctx, &in);
    ws(&o, "#OK,AUTO,READONLY=1,STATE="); ws(&o, ST[in.auto_st < 9u ? in.auto_st : 7u]); ws(&o, ",STAGE="); ws(&o, in.auto_st == 2u && in.auto_stage < 6u ? SG[in.auto_stage] : "NA");
    wk(&o, ",ITER=", in.auto_iter); wk(&o, ",HOLD=", in.auto_hold); wk(&o, ",RUNS=", in.auto_runs); wki(&o, ",ERR=", in.auto_err); ws(&o, ",REMOTE=DENIED,VALIDATED=0\n"); text_done(p, &o);
}
static void cmd_freq(struct dso_proto *p)
{
    static const char *const st[4] = { "BUSY", "VALID", "INVALID", "UNAVAILABLE" };
    struct dso_info in; struct w o = { p->buf, p->buf + DSO_BUF, 0 }; p->ops->info(p->ops->ctx, &in);
    ws(&o, "#OK,FREQ,READONLY=1,SRC=FPGA-REG18-19,STATE="); ws(&o, st[in.fq_state & 3u]); wk(&o, ",COUNTER=", in.fq_cnt); wk(&o, ",TIMECNT=", in.fq_gate); wk(&o, ",POLLS=", in.fq_polls);
    if (in.fq_state == 1) wk(&o, ",RAW=", in.fq_raw);
    ws(&o, ",UNIT=UNKNOWN,VALIDATED=0\n"); text_done(p, &o);       /* reference clock and unit of RAW are not established (stock prints only RAW/1000): never presented as Hz */
}
static void cmd_rec(struct dso_proto *p, const char *a1)
{
    struct dso_rec_info ri; struct w o = { p->buf, p->buf + DSO_BUF, 0 }; int n = -1, r;
    if (!p->ops->rec) { reply(p, "#ERR,UNSUPPORTED\n"); return; }
    if (a1) {
        if (eq(a1, "CLOSE")) n = -2;
        else { uint32_t v = 0; const char *c = a1; if (!*c) { reply(p, "#ERR\n"); return; } for (; *c; c++) { if (*c < '0' || *c > '9' || v > 100000u) { reply(p, "#ERR\n"); return; } v = v * 10u + (uint32_t)(*c - '0'); } n = (int)v; }
    }
    r = p->ops->rec(p->ops->ctx, n, &ri);
    if (r) { ws(&o, "#ERR,REC,"); wki(&o, "CODE=", r); ws(&o, "\n"); text_done(p, &o); return; }          /* unreadable / uninitialised / malformed: reported, never repaired */
    ws(&o, "#OK,REC,READONLY=1,STORE=NOR,LIVE=0"); wk(&o, ",COUNT=", ri.count); wk(&o, ",CAP=", ri.cap);
    if (ri.open) { wk(&o, ",OPEN=", ri.open_n); wk(&o, ",SLOT=", ri.slot); wk(&o, ",TB_IDX=", ri.tb_idx); wk(&o, ",CHMODE=", ri.chmode); wk(&o, ",MODE_EF=", ri.ef); wk(&o, ",WIN_FIRST=", ri.win_first); wk(&o, ",WIN_LAST=", ri.win_last); wk(&o, ",A_PROBE=", ri.a_probe); wk(&o, ",B_PROBE=", ri.b_probe); ws(&o, ",KIND=DISPLAYROWS,RAW=0"); }
    else ws(&o, ",OPEN=NONE");
    ws(&o, "\n"); text_done(p, &o);        /* a stored record is never a live capture: LIVE=0, display rows only (never raw ADC samples), no export through #WAV2/#WAV3 */
}
static void cmd_gen(struct dso_proto *p)
{
    struct dso_info in; struct w o = { p->buf, p->buf + DSO_BUF, 0 }; p->ops->info(p->ops->ctx, &in);
    ws(&o, "#OK,GEN,READONLY=1"); wk(&o, ",EN=", in.gen_en); wk(&o, ",TYPE=", in.gen_type); wk(&o, ",FREQ01=", in.gen_freq01); wk(&o, ",DUTY=", in.gen_duty); wk(&o, ",AMP=", in.gen_amp); wki(&o, ",FAULT=", in.gen_fault); wk(&o, ",OUTSTATE=", in.gen_out); ws(&o, "\n"); text_done(p, &o);
}
static int dirarg(const char *a) { return (a && a[0] == '+' && !a[1]) ? 1 : (a && a[0] == '-' && !a[1]) ? -1 : 0; }
static void do_ctl(struct dso_proto *p, unsigned item, int dir)
{
    int r = p->ops->ctl(p->ops->ctx, item, dir);
    reply(p, r == DSO_RES_OK ? "#OK\n" : r == DSO_RES_LIMIT ? "#ERR,LIMIT\n" : r == DSO_RES_GATED ? "#ERR,GATED\n" : r == DSO_RES_UNSUPPORTED ? "#ERR,UNSUPPORTED\n" : "#ERR,REFUSED\n");
}
static void handle(struct dso_proto *p, char *l)
{
    char *c = l, *a1 = 0, *a2 = 0; struct dso_info in; int d;
    if (l[0] != '#') return;                                              /* not a command: ignored without reply (R8.1) */
    while (*c && *c != ',') c++;
    if (*c == ',') { *c = 0; a1 = c + 1; for (c = a1; *c && *c != ','; c++) { } if (*c == ',') { *c = 0; a2 = c + 1; } }
    p->n_cmd++;
    if (eq(l, "#VER") && !a1) { reply(p, "#OK,V10-NATIVE R25 PROTO=2 EXPERIMENTAL\n"); return; }          /* distinct from the modified-stock string "V2.0.5-III G3-USB-0.2 EXPERIMENTAL" */
    if (eq(l, "#CAPS") && !a1) { reply(p, "#OK,CAPS,PROTO=2,FW=V10-NATIVE-R25,CMDS=VER|CAPS|STATUS|FREQ?|REC?|REC|AUTO?|SET?|MEAS|WAV2|WAV3|FREEZE|UNFREEZE|KEY|RUN|STOP|SINGLE|TB|CHSEL|CHMODE|RANGE|POS|CPL|TRIG|HPOS|ZPAN|CUR?|MEASX|MATH?|FFT?,WAV3=1,WAV2=1,ROLL=WAV2|MEAS,ROLLRAW=0,ENC=U8OFF128,MAXCNT=3000,ZOOM2=WAV2:2,INTERPRAW=0,FREQ=RAW-READONLY,REC=READONLY,GEN=STATUS-ONLY,DENIED=KEY|GEN|AUTO,UNSUPPORTED=MODE|MEM|FLASH|FPGA|CAL|RAWROLL\n"); return; }
    if (eq(l, "#STATUS") && !a1) { cmd_status(p); return; }
    if (eq(l, "#AUTO?") && !a1) { cmd_auto(p); return; }
    if (eq(l, "#AUTO")) { reply(p, "#ERR,DENIED\n"); return; }          /* R22: AUTO is local-key only */
    if (eq(l, "#FREQ?") && !a1) { cmd_freq(p); return; }
    if (eq(l, "#REC?") && !a1) { cmd_rec(p, 0); return; }
    if (eq(l, "#REC") && a1 && !a2) { cmd_rec(p, a1); return; }
    if (eq(l, "#GEN?") && !a1) { cmd_gen(p); return; }
    if (eq(l, "#GEN")) { reply(p, "#ERR,DENIED\n"); return; }                /* no remote generator control in R17 */
    if (eq(l, "#SET?") && !a1) { cmd_set(p); return; }
    if (eq(l, "#MEAS") && !a2) { cmd_meas(p, a1); return; }
    if (eq(l, "#MEASX") && !a2) { cmd_measx(p, a1); return; }
    if (eq(l, "#CUR?") && !a1) { cmd_cur(p); return; }
    if (eq(l, "#MATH?") && !a1) { cmd_math(p); return; }
    if (eq(l, "#FFT?") && !a1) { cmd_fft(p); return; }
    if (eq(l, "#WAV3")) { cmd_wave3(p, a1, a2); return; }
    if (eq(l, "#WAV2")) { cmd_wave2(p, a1, a2); return; }
    if (eq(l, "#FREEZE") && !a1) { reply(p, dso_snap_freeze(p->snaps) ? "#ERR,UNAVAILABLE,NODATA\n" : "#OK\n"); return; }
    if (eq(l, "#UNFREEZE") && !a1) { dso_snap_unfreeze(p->snaps); reply(p, "#OK\n"); return; }
    if (eq(l, "#KEY") && a1) {                                           /* syntax as R8.1; every key stays denied */
        uint32_t k; if (a2 && !((a2[0] == 'S' || a2[0] == 's') && !a2[1])) { reply(p, "#ERR\n"); return; }
        if (!dso_parse_u32(a1, &k) || k < 1u || k > 17u) { reply(p, "#ERR\n"); return; }
        reply(p, "#ERR,DENIED\n"); return;
    }
    if (eq(l, "#MODE")) { reply(p, "#ERR,UNSUPPORTED\n"); return; }       /* stock MSC/CDC/LIVE modes do not exist in the native firmware */
    if (eq(l, "#RUN") && !a1) { p->ops->info(p->ops->ctx, &in); if (in.run == 1) { reply(p, "#OK,ALREADY\n"); return; } if (in.run != 0) { reply(p, "#ERR,STATE\n"); return; } do_ctl(p, DSO_CTL_RUNSTOP, 1); return; }
    if (eq(l, "#STOP") && !a1) { p->ops->info(p->ops->ctx, &in); if (in.run == 0) { reply(p, "#OK,ALREADY\n"); return; } do_ctl(p, DSO_CTL_RUNSTOP, 1); return; }
    if (eq(l, "#SINGLE") && !a1) { do_ctl(p, DSO_CTL_SINGLE, 1); return; }
    if (eq(l, "#CHSEL") && !a1) { do_ctl(p, DSO_CTL_CHSEL, 1); return; }
    if (eq(l, "#CHMODE") && !a1) { do_ctl(p, DSO_CTL_CHMODE, 1); return; }
    if (eq(l, "#TB") && (d = dirarg(a1)) && !a2) { do_ctl(p, DSO_CTL_TIMEBASE, d); return; }
    if (eq(l, "#HPOS") && (d = dirarg(a1)) && !a2) { do_ctl(p, DSO_CTL_H_POS, d); return; }
    if (eq(l, "#ZPAN") && (d = dirarg(a1)) && !a2) { do_ctl(p, DSO_CTL_ZPAN, d); return; }
    if ((eq(l, "#RANGE") || eq(l, "#POS")) && a1 && (d = dirarg(a2)) && a1[0] && !a1[1] && (a1[0] == 'A' || a1[0] == 'a' || a1[0] == 'B' || a1[0] == 'b')) {
        int b = (a1[0] | 32) == 'b', pos = eq(l, "#POS");
        do_ctl(p, pos ? (b ? DSO_CTL_B_POS : DSO_CTL_A_POS) : (b ? DSO_CTL_B_RANGE : DSO_CTL_A_RANGE), d); return;
    }
    if (eq(l, "#PROBE") && a1 && !a2 && (eq(a1, "A") || eq(a1, "B"))) { do_ctl(p, eq(a1, "B") ? DSO_CTL_B_PROBE : DSO_CTL_A_PROBE, 1); return; }
    if (eq(l, "#CPL") && a1 && !a2 && (eq(a1, "A") || eq(a1, "B"))) { do_ctl(p, eq(a1, "B") ? DSO_CTL_B_CPL : DSO_CTL_A_CPL, 1); return; }
    if (eq(l, "#TRIG") && a1 && !a2) {
        if (eq(a1, "SRC")) { do_ctl(p, DSO_CTL_TRIG_SRC, 1); return; }
        if (eq(a1, "SWEEP")) { do_ctl(p, DSO_CTL_TRIG_SWEEP, 1); return; }
        if (eq(a1, "SLOPE")) { do_ctl(p, DSO_CTL_TRIG_SLOPE, 1); return; }
        if (eq(a1, "LVL")) { do_ctl(p, DSO_CTL_LEVEL_MODE, 1); return; }
    }
    p->n_err++; reply(p, "#ERR\n");                                       /* includes the legacy MOD memory/flash/FPGA commands, which are intentionally absent */
}
static void pump(struct dso_proto *p)
{
    uint8_t t[96];
    while (busy(p)) {
        uint32_t n = 0, got;
        if (!p->tx.up(p->tx.ctx)) { reset_state(p); return; }              /* link lost mid-reply: drop it, release the snapshot */
        if (p->boff < p->blen) { while (n < sizeof t && p->boff + n < p->blen) { t[n] = (uint8_t)p->buf[p->boff + n]; n++; } }
        else if (p->kind != K_TEXT && p->body_pos < p->body_len) { while (n < sizeof t && p->body_pos + n < p->body_len) { t[n] = (uint8_t)body_char(p, p->body_pos + n); n++; } }
        if (!n) { if (p->job) dso_snap_release(p->snaps); p->job = 0; p->kind = K_NONE; p->blen = p->boff = 0; return; }
        got = p->tx.write(p->tx.ctx, t, n);
        if (p->boff < p->blen) p->boff += got; else p->body_pos += got;
        if (got < n) return;                                                /* backpressure: continue on the next call */
    }
}
void dso_proto_service(struct dso_proto *p)
{
    int c;
    if (p->seen_epoch != p->tx.epoch(p->tx.ctx)) { p->seen_epoch = p->tx.epoch(p->tx.ctx); reset_state(p); }
    pump(p);
    while (!busy(p) && p->tx.up(p->tx.ctx) && (c = p->tx.rx(p->tx.ctx)) >= 0) {
        if (c == '\r' || c == '\n') {
            if (p->overflow) { reply(p, "#ERR\n"); p->overflow = 0; p->line_len = 0; }
            else if (p->line_len) { p->line[p->line_len] = 0; p->line_len = 0; handle(p, p->line); }
            pump(p);
        } else if (p->line_len < DSO_LINE_MAX) p->line[p->line_len++] = (char)c;
        else p->overflow = 1;
    }
}
