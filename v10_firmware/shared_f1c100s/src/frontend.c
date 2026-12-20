#include "frontend.h"
static int32_t rd32(const uint8_t *p) { return (int32_t)((uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24); }
static int64_t rd64(const uint8_t *p) { return (int64_t)((uint64_t)(uint32_t)rd32(p) | (uint64_t)(uint32_t)rd32(p + 4) << 32); }

void fe_gain_flags(int32_t v, uint8_t *f1, uint8_t *f2, uint8_t *f3)
{
    if (v >= 500000) v = v / 50;                                    /* smull by 0x51EB851F then asr 4 (not 5): signed /50 (verified in the model) */
    *f1 = 1; *f2 = 1; *f3 = 0;                              /* default path 0x80020A60: f3=0, f2=1, f1=1 (also v == 50000) */
    if (v == 50000) return;
    if (v < 50000) {
        if (v == 10000) { *f3 = 0; *f2 = 0; *f1 = 0; }
        else if (v == 20000) { *f3 = 0; *f2 = 0; *f1 = 1; }
        else if (v == 40000) { *f3 = 0; *f2 = 1; *f1 = 0; }
    } else {
        if (v == 100000) { *f3 = 1; *f2 = 0; *f1 = 0; }
        else if (v == 200000) { *f3 = 1; *f2 = 0; *f1 = 1; }
    }
}
uint32_t fe_pack_a(uint32_t sh, uint32_t w0, uint32_t f3)
{
    uint32_t b0 = w0 & 255, b1 = (w0 >> 8) & 255, b2 = (w0 >> 16) & 255, b3 = w0 >> 24;
    return (sh & ~0x1F00u) | (b0 << 8) | (b1 << 9) | (b2 << 11) | (b3 << 10) | ((f3 & 255) << 12);
}
uint32_t fe_pack_b(uint32_t sh, uint32_t w0, uint32_t f3)
{
    uint32_t b0 = w0 & 255, b1 = (w0 >> 8) & 255, b2 = (w0 >> 16) & 255, b3 = w0 >> 24;
    return (sh & ~0x3E0000u) | (b1 << 17) | (b3 << 18) | (b2 << 19) | ((f3 & 255) << 20) | (b0 << 21);
}
uint32_t fe_set_b16(uint32_t sh, int s2_is_1) { return s2_is_1 ? (sh & ~0x10000u) : (sh | 0x10000u); }
void fe_shift_out(const struct fe_pd *p, uint32_t word)
{
    uint32_t base = p->rd(p->ctx) & ~0xE0000u;
    for (unsigned by = 0; by < 3; by++, word >>= 8)
        for (unsigned bit = 0; bit < 8; bit++) {
            if (word & (0x80u >> bit)) { p->wr(p->ctx, base | FE_PD_DATA_DATA); p->wr(p->ctx, base | FE_PD_DATA_DATA | FE_PD_DATA_CLK); }
            else { p->wr(p->ctx, base); p->wr(p->ctx, base | FE_PD_DATA_CLK); }
        }
    p->wr(p->ctx, base | FE_PD_DATA_LATCH); p->wr(p->ctx, base);
}
uint32_t fe_channel_word(const uint8_t *s, int ch, uint32_t *f3)
{
    int32_t v = rd32(s + (ch ? 0x90 : 0x4C)); uint8_t coup = s[ch ? 0xB4 : 0x74] == 1, f1, f2, f3b;
    fe_gain_flags(v, &f1, &f2, &f3b);
    *f3 = f3b;
    return (uint32_t)coup | (uint32_t)(v > 200000) << 8 | (uint32_t)f1 << 16 | (uint32_t)f2 << 24;
}
int fe_offset_value(const uint8_t *s, const uint8_t *cal, int ch, uint32_t *out)
{
    int32_t v = rd32(s + (ch ? 0x90 : 0x4C)); int64_t o = rd64(s + (ch ? 0x98 : 0x58)), val;
    uint8_t idx = s[ch ? 0x8C : 0x4A];
    if (idx > 13) return FE_ERR_RANGE;
    if (v < 100000) { if (v <= 0) return FE_ERR_RANGE; val = (int64_t)((uint64_t)o * (uint64_t)(uint32_t)(100000 / v)); }
    else { int32_t q = (int32_t)(((int64_t)v * 0x14F8B589LL) >> 45) - (v >> 31); val = q ? o / q : 0; }
    if (s[1] != 5) {
        uint32_t g = 0; int have = 0;
        if (o > 0) { g = (uint32_t)rd32(cal + (ch ? 0x84 : 0x80)); have = 1; } else if (o < 0) { g = (uint32_t)rd32(cal + (ch ? 0x8C : 0x88)); have = 1; }
        if (have) val = (int64_t)((uint64_t)val * g) / 1000;
    }
    *out = (uint32_t)val + (uint32_t)rd32(cal + (ch ? 0x38 + 4 * idx : 4 * idx));
    return 0;
}
uint32_t fe_dac_word(uint32_t a, uint32_t b)
{
    uint64_t qa = ((uint64_t)a << 12) / 3300000u, qb = ((uint64_t)b << 12) / 3300000u;
    return (uint32_t)(qa < 0x1000 ? qa : 0xFFF) | (uint32_t)(qb < 0x1000 ? qb : 0xFFF) << 12;
}

void fe_cal_defaults(uint8_t *cal)
{
    for (unsigned i = 0; i < FE_CAL_SIZE; i++) cal[i] = 0;
    for (unsigned i = 0; i < 28; i++) { cal[4 * i] = 0x30; cal[4 * i + 1] = 0x1B; cal[4 * i + 2] = 0x0F; cal[4 * i + 3] = 0; }   /* 0x000F1B30 = 990000 */
    for (unsigned o = 0x80; o <= 0x8C; o += 4) { cal[o] = 0xE8; cal[o + 1] = 0x03; }                                             /* 1000 */
}
int fe_init(struct fe_state *f, const struct fe_pd *p)
{
    if (!f || !p || !p->cfg) return FE_ERR_RANGE;
    p->cfg(p->ctx, 3, 0xE0000u, 1, 2); p->cfg(p->ctx, 3, 0x1800u, 0, 2); p->cfg(p->ctx, 4, 0x800u, 0, 2);
    p->wr(p->ctx, p->rd(p->ctx) & ~0xE0000u);
    f->word &= ~(0x400000u | 0x2000u); f->applied[0] = f->applied[1] = 0;
    fe_shift_out(p, f->word);
    return 0;
}
int fe_apply(struct fe_state *f, const struct fe_pd *p, const struct fpga_ops *o, const uint8_t *s, const uint8_t *cal, int ch)
{
    uint32_t w0, f3, val; int r;
    if (!f || !p || !o || ch < 0 || ch > 1) return FE_ERR_RANGE;
    if (fe_offset_value(s, cal, ch, &val)) return FE_ERR_RANGE;                    /* validated before any output */
    if (ch == 0) { f->word = fe_set_b16(f->word, s[2] == 1); fe_shift_out(p, f->word); }
    w0 = fe_channel_word(s, ch, &f3);
    f->word = ch ? fe_pack_b(f->word, w0, f3) : fe_pack_a(f->word, w0, f3); fe_shift_out(p, f->word);
    if (ch) f->dac_b = val; else f->dac_a = val;
    if ((r = o->reg_write(0x13, fe_dac_word(f->dac_a, f->dac_b)))) return r;
    f->applied[ch] = 1;
    return 0;
}
int fe_reg1a_value(const uint8_t *s, const uint8_t *cal, uint32_t *v)
{
    if (!s || !cal || !v) return FE_ERR_RANGE;
    *v = (s[2] != 0 || s[1] == 5) ? 0u : (uint32_t)(int32_t)(int8_t)cal[0x70 + 8];   /* ldrsb [0x801F1300+0x78] */
    return 0;
}
