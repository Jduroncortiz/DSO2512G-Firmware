#include "acq_ctrl.h"
int acq_f32_scale_sub1_to_u32(uint32_t b, int halve, uint32_t *out)
{
    /* Stock: [if chb==0] F = ldexp(F,-1) (0x80023C38); x = f2u(F - 1.0f) (0x80023918, 0x8002348C). Reconstructed only where the result is exact:
     * non-negative normal F, exponent field >= 2 when halving, F in [1,2^24) after halving (so F-1 is exact and trunc(F-1) = trunc(F)-1). */
    uint32_t e = (b >> 23) & 0xFFu;
    if ((b >> 31) || e == 0 || e == 0xFFu) return FPGA_ERR_RANGE;
    if (halve) { if (e < 2) return FPGA_ERR_RANGE; b -= 1u << 23; e--; }
    if (e < 127 || e >= 127 + 24) return FPGA_ERR_RANGE;
    uint32_t m = (b & 0x7FFFFFu) | 0x800000u, sh = 23 - (e - 127);
    uint32_t t = m >> sh;                       /* trunc(F), >= 1 */
    if (out) *out = t - 1u;
    return FPGA_OK;
}
int acq_f32_mul_trunc_u32(uint32_t n, uint32_t fb, uint32_t *out)
{
    uint32_t e = (fb >> 23) & 0xFFu;
    if ((fb >> 31) || e == 0 || e == 0xFFu || n == 0 || n > 65536u) return FPGA_ERR_RANGE;
    uint64_t P = (uint64_t)n * ((fb & 0x7FFFFFu) | 0x800000u);       /* exact, < 2^41 */
    int ex = (int)e - 127 - 23;                                       /* value = P * 2^ex */
    int bl = 0; for (uint64_t t = P; t; t >>= 1) bl++;
    if (bl > 24) {                                                    /* round to 24 significant bits, nearest even */
        int k = bl - 24; uint64_t half = 1ull << (k - 1), rem = P & ((1ull << k) - 1);
        P >>= k; ex += k;
        if (rem > half || (rem == half && (P & 1u))) P++;
    }
    uint64_t x;
    if (ex >= 0) { if (ex > 31 || (P << ex) >> 32) return FPGA_ERR_RANGE; x = P << ex; }
    else x = -ex >= 64 ? 0 : P >> -ex;
    if (out) *out = (uint32_t)x;
    return FPGA_OK;
}
int32_t acq_start_index(const struct acq_cfg *c)
{
    int32_t r = (int32_t)((uint32_t)c->ring_head - (uint32_t)c->ring_tail);
    int clamp = 0, zero = 0;
    if (c->flag_ed) { if (!c->flag_ee) { if (c->mode) zero = 1; else clamp = 1; } }   /* 0x8000F6D4..F6F8 */
    if (zero) r = 0;
    else if (clamp) { if (r < 0) r = 0; }
    else if (r < 0) r = (int32_t)((uint32_t)r + (uint32_t)c->ring_size);                /* 0x8000F70C addlt */
    else if (c->ring_size <= r) r = (int32_t)((uint32_t)r - (uint32_t)c->ring_size);    /* 0x8000F718 suble */
    if (c->chb_enable == 1) r = (int32_t)((uint32_t)r << 1);
    return r;
}
uint8_t acq_reg2_compose(uint8_t sh, const struct acq_cfg *c)
{
    return (uint8_t)((sh & ~0x47u) | c->chb_enable | ((uint32_t)c->flag_157 << 6) | ((uint32_t)c->flag_ed << 2));
}
uint32_t acq_trigger_word(uint8_t en, uint8_t b16, int16_t v)
{
    int lo, hi;
    if (en) { lo = v; hi = (int16_t)(v + 10); } else { lo = (int16_t)(v - 10); hi = v; }
    if (lo > 250) lo = 250; else if (lo < 8) lo = 8;
    if (hi > 250) hi = 250; else if (hi < 8) hi = 8;
    return ((uint32_t)en << 17) | ((uint32_t)b16 << 16) | ((uint32_t)hi << 8) | (uint32_t)lo;
}
static int w(const struct fpga_ops *o, uint8_t r, uint32_t v) { return o && o->reg_write ? o->reg_write(r, v) : FPGA_ERR_RANGE; }
int acq_cmd_init(const struct fpga_ops *o) { return w(o, ACQ_REG_CMD, ACQ_CMD_INIT); }
int acq_cmd_start(const struct fpga_ops *o) { return w(o, ACQ_REG_CMD, ACQ_CMD_START); }
int acq_cmd_force_trigger(const struct fpga_ops *o) { return w(o, ACQ_REG_CMD, ACQ_CMD_FORCE); }
int acq_setup_capture(const struct fpga_ops *o, struct acq_hw_shadow *sh, const struct acq_cfg *c, unsigned flag)
{
    uint32_t x; int r;
    if (!o || !sh || !c) return FPGA_ERR_RANGE;
    if ((r = acq_f32_scale_sub1_to_u32(c->mult_bits, c->chb_enable == 0, &x))) return r;   /* before any write */
    uint32_t addr = (uint32_t)acq_start_index(c) & 0xFFFFFu;                                  /* lsl #12 / lsr #12 */
    uint32_t n = (uint32_t)((uint32_t)c->win_last - (uint32_t)c->win_first) + 1u;
    uint8_t s = (uint8_t)((sh->reg2 & ~8u) | (flag << 3));                                   /* stock does not mask `flag` */
    sh->reg2 = s;
    if ((r = w(o, ACQ_REG_CTRL2, s)) || (r = w(o, ACQ_REG_START, addr)) || (r = w(o, ACQ_REG_DEPTH, x)) ||
        (r = w(o, ACQ_REG_COUNT, n))) return r;
    return w(o, ACQ_REG_CMD, ACQ_CMD_LATCH);
}
int acq_get_trigger_pos(const struct fpga_ops *o, const struct acq_cfg *c, int32_t *pos)
{
    uint32_t v; int r;
    if (!o || !c || !pos || !o->reg_read) return FPGA_ERR_RANGE;
    if ((r = o->reg_read(ACQ_REG_TRIGPOS, &v))) return r;
    int32_t p = (int32_t)v;
    if (!c->flag_ed) { int32_t d = (int32_t)(v - 4u); p = d >= 0 ? d : (int32_t)((uint32_t)d + c->trig_wrap); }   /* subs/bpl, add [0x8009E300] */
    if (c->chb_enable == 1) p = (int32_t)(((uint32_t)p + ((uint32_t)p >> 31))) >> 1;   /* signed /2 toward zero */
    *pos = p;
    return FPGA_OK;
}
int acq_write_trigger(const struct fpga_ops *o, uint8_t en, uint8_t b16, int16_t v) { return w(o, ACQ_REG_TRIG, acq_trigger_word(en, b16, v)); }
int acq_apply_reg2(const struct fpga_ops *o, struct acq_hw_shadow *sh, const struct acq_cfg *c)
{
    if (!o || !sh || !c) return FPGA_ERR_RANGE;
    sh->reg2 = acq_reg2_compose(sh->reg2, c);
    return w(o, ACQ_REG_CTRL2, sh->reg2);
}
int acq_apply_window_regs(const struct fpga_ops *o, const struct acq_cfg *c)
{
    int r; uint32_t a = c->chb_enable == 1 ? c->win_a << 1 : c->win_a, b = c->chb_enable == 1 ? c->win_b << 1 : c->win_b;
    if ((r = w(o, ACQ_REG_WIN_A, a + 0x400u)) || (r = w(o, ACQ_REG_WIN_B, b + 0x400u)) || (r = w(o, ACQ_REG_CMD, ACQ_CMD_REG2_A))) return r;
    return w(o, ACQ_REG_CMD, ACQ_CMD_REG2_B);
}
int acq_arm_reg(const struct fpga_ops *o, struct acq_hw_shadow *sh)
{
    if (!o || !sh) return FPGA_ERR_RANGE;
    sh->reg6 |= 1u; int r = w(o, ACQ_REG_ARM, sh->reg6);
    if (!r) sh->armed = 1;
    return r;
}
int acq_disarm_reg(const struct fpga_ops *o, struct acq_hw_shadow *sh)
{
    if (!o || !sh) return FPGA_ERR_RANGE;
    sh->reg6 &= (uint8_t)~1u; int r = w(o, ACQ_REG_ARM, sh->reg6);
    if (!r) sh->armed = 0;
    return r;
}
int acq_status(const struct fpga_ops *o, int *b0, int *b1)
{
    uint32_t v; int r;
    if (!o || !o->reg_read) return FPGA_ERR_RANGE;
    if ((r = o->reg_read(ACQ_REG_STATUS, &v))) return r;
    if (b0) *b0 = (int)(v & 1u);
    if (b1) *b1 = (int)((v >> 1) & 1u);
    return FPGA_OK;
}
