#include "gen.h"
#define NATIVE_2PI 6.2832   /* stock constant (0x401921FF2E48E8A7), not 2*pi */
static double gsin(double x)
{
    const double pi = 3.14159265358979323846, tp = 6.28318530717958647692;
    int k = (int)(x / tp); x -= k * tp;
    if (x > pi) x -= tp; else if (x < -pi) x += tp;
    double t = x, s = x, x2 = x * x;
    for (int n = 1; n < 20; n++) { t *= -x2 / ((2 * n) * (2 * n + 1)); s += t; }
    return s;
}
void gen_init(struct gen_state *g, const uint8_t *rom)
{
    g->cfg.enable = 0; g->cfg.type = 0; g->cfg.duty = 500; g->cfg.freq01 = 10000; g->cfg.amp = 2510;
    g->fault = 0; g->prng = 1; g->rom = rom;
}
uint32_t gen_freq_word(uint32_t f)
{
    uint64_t q = ((uint64_t)f << 28) / 125000000ull;
    return (uint32_t)(q / 10 + (q % 10 >= 5 ? 1 : 0));
}
uint32_t gen_duty_word(uint32_t d) { return (uint32_t)(((uint64_t)d << 28) / 1000ull); }
uint32_t gen_max_freq01(uint8_t type) { return type == 0 ? 100000000u : 20000000u; }
static uint32_t amp_scale(uint32_t tok, uint32_t v)
{
    if (tok == 3010) return (uint32_t)(((uint64_t)(30 * v) * 0x3e0f83e1ull) >> 32) >> 3;
    if (tok == 3000) return v;
    if (tok == 2510) return (uint32_t)((((uint64_t)(27 * v) * 0x75075075ull) + 0x75075075ull) >> 32) >> 4;
    return (uint32_t)(((uint64_t)(26 * v) * 0x88888889ull) >> 32) >> 4;
}
int gen_table_build(struct gen_state *g, uint8_t type, uint16_t out[256])
{
    uint32_t i, r4 = (uint32_t)(((uint64_t)(g->cfg.duty << 8) * 0x10624dd3ull) >> 32) >> 6;
    if (type == GEN_TYPE_OFF) { for (i = 0; i < 256; i++) out[i] = 0; return GEN_OK; }   /* stock memset: not scaled */
    switch (type) {
    case 0: for (i = 0; i < 256; i++) { int32_t v = (int32_t)(128.0 + 128.0 * gsin(i * NATIVE_2PI / 256.0)); out[i] = (uint16_t)(v > 255 ? 255 : v); } break;
    case 1: for (i = 0; i < 256; i++) out[i] = i < r4 ? 255 : 0; break;
    case 2:
        if (r4 == 0 || r4 >= 256) return GEN_ERR_ARG;
        for (i = 0; i < 256; i++) out[i] = (uint16_t)(i <= r4 ? 255 * i / r4 : 255 * (256 - i) / (256 - r4));
        break;
    case 3: for (i = 0; i < 256; i++) out[i] = (uint16_t)i; break;
    case 4: for (i = 0; i < 256; i++) out[i] = i < 128 ? (uint16_t)(int32_t)(255.0 * gsin(i * NATIVE_2PI / 256.0)) : 0; break;
    case 5: for (i = 0; i < 128; i++) out[i] = out[i + 128] = (uint16_t)(int32_t)(255.0 * gsin(i * NATIVE_2PI / 256.0)); break;
    case 6: if (!g->rom) return GEN_ERR_UNSUP; for (i = 0; i < 256; i++) out[i] = g->rom[i]; break;
    case 7: for (i = 0; i < 256; i++) { g->prng = g->prng * 1664525u + 1013904223u; out[i] = (uint16_t)((g->prng >> 8) % 255u); } break;  /* stock rand() sequence not reproduced */
    default: return GEN_ERR_UNSUP;
    }
    for (i = 0; i < 256; i++) out[i] = (uint16_t)amp_scale(g->cfg.amp, out[i]);
    return GEN_OK;
}
static int wr(const struct fpga_ops *o, uint8_t r, uint32_t v) { return o->reg_write(r, v) ? GEN_ERR_HW : GEN_OK; }
int gen_set_freq_duty(const struct fpga_ops *o, uint32_t f, uint32_t d)
{
    if (!o || f > 100000000u || d > 1000) return GEN_ERR_ARG;
    int r = wr(o, GEN_REG_DDS, gen_freq_word(f)); return r ? r : wr(o, GEN_REG_DUTY, gen_duty_word(d));
}
int gen_table_load(const struct fpga_ops *o, struct acq_hw_shadow *sh, const uint16_t t[256], uint32_t f, uint32_t d)
{
    uint8_t keep = sh->reg6 & GEN_R6_OUT; int r; unsigned i;
    if (!o || !t || f > 100000000u || d > 1000) return GEN_ERR_ARG;
    sh->reg6 = (uint8_t)((sh->reg6 & ~GEN_R6_OUT) | GEN_R6_TBL);
    if ((r = wr(o, ACQ_REG_ARM, sh->reg6))) return r;
    for (i = 0; i < 256; i++) if ((r = wr(o, GEN_REG_DDS, t[i]))) return r;
    sh->reg6 = (uint8_t)((sh->reg6 | keep) & ~GEN_R6_TBL);
    if ((r = wr(o, ACQ_REG_ARM, sh->reg6))) return r;
    return gen_set_freq_duty(o, f, d);
}
int gen_disable(const struct fpga_ops *o, struct acq_hw_shadow *sh, struct gen_state *g)
{
    uint16_t z[256]; int r; unsigned i;
    for (i = 0; i < 256; i++) z[i] = 0;
    g->cfg.enable = 0;
    r = gen_table_load(o, sh, z, g->cfg.freq01, g->cfg.duty);
    sh->reg6 &= (uint8_t)~GEN_R6_OUT;
    { int r2 = wr(o, ACQ_REG_ARM, sh->reg6); if (!r) r = r2; }
    if (r) g->fault = r;
    return r;
}
int gen_enable(const struct fpga_ops *o, struct acq_hw_shadow *sh, struct gen_state *g)
{
    uint16_t t[256]; int r;
    if (g->fault) return GEN_ERR_FAULT;
    if (g->cfg.freq01 > gen_max_freq01(g->cfg.type) || g->cfg.duty < 10 || g->cfg.duty > 990) return GEN_ERR_ARG;
    if ((r = gen_table_build(g, g->cfg.type, t))) return r;
    sh->reg6 &= (uint8_t)~GEN_R6_OUT;                                /* output stays off while the table is written */
    if ((r = gen_table_load(o, sh, t, g->cfg.freq01, g->cfg.duty))) { g->fault = r; gen_disable(o, sh, g); return r; }
    sh->reg6 |= GEN_R6_OUT;
    if ((r = wr(o, ACQ_REG_ARM, sh->reg6))) { g->fault = r; sh->reg6 &= (uint8_t)~GEN_R6_OUT; return r; }
    g->cfg.enable = 1; return GEN_OK;
}
void gen_clear_fault(struct gen_state *g) { g->fault = 0; }
