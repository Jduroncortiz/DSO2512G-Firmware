#include "acq_session.h"
void acq_session_init(struct acq_session *s, const struct fpga_ops *o, uint8_t *a, uint32_t ca, uint8_t *b, uint32_t cb)
{
    uint8_t *p = (uint8_t *)s; for (unsigned i = 0; i < sizeof *s; i++) p[i] = 0;
    s->ops = o; s->buf[0] = a; s->cap[0] = ca; s->buf[1] = b; s->cap[1] = cb;
    s->poll_us = 1000; s->budget_polls = 2000; s->state = ACQ_NO_CONFIG;
}
int acq_session_set_cfg(struct acq_session *s, const struct acq_cfg *c, int64_t d0)
{
    uint32_t x, n;
    if (!s || !c) return FPGA_ERR_RANGE;
    n = (uint32_t)((uint32_t)c->win_last - (uint32_t)c->win_first) + 1u;
    if (acq_f32_mul_trunc_u32(n, c->mult_bits, &x) || acq_f32_scale_sub1_to_u32(c->mult_bits, c->chb_enable == 0, &n)) { s->state = ACQ_NO_CONFIG; return ACQ_ERR_PLAN; }
    s->cfg = *c; s->scale_d0 = d0; s->state = ACQ_READY; s->last_err = 0; s->rec.valid = 0;
    return FPGA_OK;
}
static int wait_done(struct acq_session *s)
{
    for (uint32_t i = 0; i < s->budget_polls; i++) {
        int b0, b1, r = acq_status(s->ops, &b0, &b1);
        if (r) return r;
        if (b1) return FPGA_OK;
        if ((r = s->ops->delay_us(s->poll_us))) return r;
    }
    return FPGA_ERR_TIMEOUT;
}
static int fail(struct acq_session *s, int e)
{
    (void)acq_disarm_reg(s->ops, &s->sh);
    s->rec.valid = 0; s->state = ACQ_FAULT; s->last_err = e;
    return e;
}
int acq_session_capture(struct acq_session *s)
{
    struct acq_plan pl; uint32_t x, n; int r; int32_t tp = 0, start;
    if (!s || !s->ops) return FPGA_ERR_RANGE;
    if (s->state == ACQ_NO_CONFIG) return ACQ_ERR_NOCFG;
    if (s->state != ACQ_READY) return FPGA_ERR_STATE;
    const struct acq_cfg *c = &s->cfg;
    n = (uint32_t)((uint32_t)c->win_last - (uint32_t)c->win_first) + 1u;
    if (acq_f32_mul_trunc_u32(n, c->mult_bits, &x) || acq_plan_make(n, x, s->scale_d0, &pl)) return s->rec.valid = 0, ACQ_ERR_PLAN;                       /* argument checks: no FPGA access, state unchanged */
    if (pl.count > s->cap[0] || (c->chb_enable == 1 && pl.count > s->cap[1]) || !s->buf[0] || (c->chb_enable == 1 && !s->buf[1])) return s->rec.valid = 0, ACQ_ERR_BUF;
    start = acq_ring_start_checked(c->ring_head, c->ring_tail, c->ring_size, c->flag_ed != 0 && c->flag_ee == 0);
    if (start < 0) return s->rec.valid = 0, ACQ_ERR_PLAN;
    s->state = ACQ_CAPTURING; s->rec.valid = 0;
    for (unsigned ch = 0; ch < (c->chb_enable == 1 ? 2u : 1u); ch++) {
        struct fpga_sample_req rq;
        if ((r = acq_setup_capture(s->ops, &s->sh, c, ch)) || (r = wait_done(s))) return fail(s, r);
        if (ch == 0 && (r = acq_get_trigger_pos(s->ops, c, &tp))) return fail(s, r);
        rq.dst = s->buf[ch]; rq.start = (uint32_t)start; rq.count = pl.count; rq.single = (uint8_t)(c->chb_enable == 1 && ch == 0);
        rq.chb_enable = c->chb_enable == 1; rq.param = pl.param;
        if ((r = fpga_sample_read(s->ops, &s->sh.reg2, &rq))) return fail(s, r);
    }
    s->rec.seq++; s->rec.roll = s->rec.partial = 0; s->rec.interp = 0; s->rec.trig_pos = tp; s->rec.count = pl.count; s->rec.param = pl.param; s->rec.chb = c->chb_enable == 1; s->rec.valid = 1;
    s->state = ACQ_READY;
    return FPGA_OK;
}
int acq_roll_fetch_plan(const struct acq_cfg *c, int64_t d0, int32_t *start, struct acq_plan *pl)
{
    uint32_t n, x; int32_t st;
    if (!c || !start || !pl || c->flag_ed == 0 || c->mode == 2 || c->win_first > c->win_last) return -1;
    n = (uint32_t)((uint32_t)c->win_last - (uint32_t)c->win_first) + 1u;
    if (acq_f32_mul_trunc_u32(n, c->mult_bits, &x) || acq_plan_make(n, x, d0, pl)) return -1;
    st = acq_ring_start_checked(c->ring_head, c->ring_tail, c->ring_size, c->flag_ee == 0);   /* roll: clamp (0x8001788C) while the window is still filling, wrap once it is full (s[0xEE]!=0) */
    if (st < 0) return -1;
    *start = st; return 0;
}
int acq_session_roll_fetch(struct acq_session *s)
{
    struct acq_plan pl; int32_t start; int r;
    if (!s || !s->ops) return FPGA_ERR_RANGE;
    if (s->state == ACQ_NO_CONFIG) return ACQ_ERR_NOCFG;
    if (s->state != ACQ_READY) return FPGA_ERR_STATE;
    const struct acq_cfg *c = &s->cfg;
    if (acq_roll_fetch_plan(c, s->scale_d0, &start, &pl)) return s->rec.valid = 0, ACQ_ERR_PLAN;
    if (pl.count > s->cap[0] || (c->chb_enable == 1 && pl.count > s->cap[1]) || !s->buf[0] || (c->chb_enable == 1 && !s->buf[1])) return s->rec.valid = 0, ACQ_ERR_BUF;
    s->state = ACQ_CAPTURING; s->rec.valid = 0;
    for (unsigned ch = 0; ch < (c->chb_enable == 1 && !s->roll_skip_b ? 2u : 1u); ch++) {
        struct fpga_sample_req rq;
        rq.dst = s->buf[ch]; rq.start = (uint32_t)start; rq.count = pl.count; rq.single = (uint8_t)(c->chb_enable == 1 && ch == 0);
        rq.chb_enable = c->chb_enable == 1; rq.param = pl.param;
        if ((r = fpga_sample_read(s->ops, &s->sh.reg2, &rq))) return fail(s, r);
    }
    s->rec.seq++; s->rec.count = pl.count; s->rec.param = pl.param; s->rec.chb = c->chb_enable == 1 && !s->roll_skip_b; s->rec.roll = 1; s->rec.interp = 0; s->rec.partial = c->win_first != 0; s->rec.valid = 1;
    s->state = ACQ_READY;
    return FPGA_OK;
}
int acq_session_fast_begin(struct acq_session *s)
{
    if (!s || !s->ops) return FPGA_ERR_RANGE;
    if (s->state == ACQ_NO_CONFIG) return ACQ_ERR_NOCFG;
    if (s->state != ACQ_READY) return FPGA_ERR_STATE;
    s->state = ACQ_CAPTURING; s->rec.valid = 0; s->rec.interp = 0; return FPGA_OK;
}
int acq_session_fast_fetch(struct acq_session *s, uint8_t *dst, uint32_t start, uint32_t count, unsigned chan)
{
    struct fpga_sample_req rq; int r;
    if (!s || s->state != ACQ_CAPTURING || !dst) return FPGA_ERR_STATE;
    rq.dst = dst; rq.start = start; rq.count = count; rq.single = (uint8_t)(s->cfg.chb_enable == 1 && chan == 0); rq.chb_enable = s->cfg.chb_enable == 1; rq.param = 1;
    if ((r = fpga_sample_read(s->ops, &s->sh.reg2, &rq))) return fail(s, r);
    return FPGA_OK;
}
int acq_session_norm_fetch(struct acq_session *s, uint8_t *dst, uint32_t start, uint32_t count, unsigned chan, uint32_t param)
{
    struct fpga_sample_req rq; int r;
    if (!s || !s->ops || !dst) return FPGA_ERR_RANGE;
    if (s->state != ACQ_READY) return FPGA_ERR_STATE;
    rq.dst = dst; rq.start = start; rq.count = count; rq.single = (uint8_t)(s->cfg.chb_enable == 1 && chan == 0); rq.chb_enable = s->cfg.chb_enable == 1; rq.param = param;
    if ((r = fpga_sample_read(s->ops, &s->sh.reg2, &rq))) return fail(s, r);
    return FPGA_OK;
}
void acq_session_fast_end(struct acq_session *s, int ok)
{
    if (!s || s->state != ACQ_CAPTURING) return;
    if (ok) { s->rec.seq++; s->rec.roll = s->rec.partial = 0; s->rec.interp = 1; s->rec.valid = 0; s->state = ACQ_READY; }
    else s->state = ACQ_READY;                                     /* validation/geometry refusal: no hardware error, nothing published */
}
int acq_session_clear_fault(struct acq_session *s)
{
    if (!s || s->state != ACQ_FAULT) return FPGA_ERR_STATE;
    s->state = ACQ_READY; return FPGA_OK;
}
const uint8_t *acq_session_samples(const struct acq_session *s, unsigned ch, uint32_t *n)
{
    if (!s || !s->rec.valid || ch > 1 || (ch == 1 && !s->rec.chb)) return 0;
    if (n) *n = s->rec.count;
    return s->buf[ch];
}
int acq_read_maxmin(struct acq_session *s, uint8_t *p0, uint8_t *p1) { return s ? acq_read_maxmin_cfg(s, &s->cfg, p0, p1) : FPGA_ERR_RANGE; }
int acq_read_maxmin_cfg(struct acq_session *s, const struct acq_cfg *c, uint8_t *p0, uint8_t *p1)
{
    uint8_t *dst[2]; dst[0] = p0; dst[1] = p1;
    if (!s || !s->ops || !c || s->state != ACQ_READY) return s ? FPGA_ERR_STATE : FPGA_ERR_RANGE;
    uint32_t len = 2u * ((uint32_t)((uint32_t)c->win_last - (uint32_t)c->win_first) + 1u);
    if (!p0 || !p1 || len > 1000u) return FPGA_ERR_RANGE;                      /* stock 0x80015344 silently returns when len > 1000 */
    for (unsigned pass = 0; pass < 2; pass++) {
        int r;
        if ((r = acq_setup_capture(s->ops, &s->sh, c, pass)) || (r = wait_done(s))) return fail(s, r);
        if ((r = s->ops->burst_begin(0x0A))) return fail(s, r);
        r = s->ops->burst_read(dst[pass], len);
        int e = s->ops->burst_end();
        if (r || e) return fail(s, r ? r : e);
    }
    return FPGA_OK;
}
