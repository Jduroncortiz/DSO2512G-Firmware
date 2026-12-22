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
    g->fault = 0; g->out_state = GEN_OUT_UNCONFIRMED; g->prng = 1; g->rom = rom;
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
/* Bounded best-effort disable: reg-6 shadow bits 1 (output) and 2 (table mode) cleared, at most two write attempts, no table access. An acknowledged write is the only
 * evidence of the output state that exists (no read-back); it is never reported as physical confirmation. */
int gen_force_off(const struct fpga_ops *o, struct acq_hw_shadow *sh, struct gen_state *g)
{
    int r = GEN_ERR_ARG;
    if (!o || !sh || !g) return GEN_ERR_ARG;
    g->cfg.enable = 0;
    sh->reg6 &= (uint8_t)~(GEN_R6_OUT | GEN_R6_TBL);
    for (unsigned n = 0; n < 2u && r; n++) r = wr(o, ACQ_REG_ARM, sh->reg6);
    if (r) { g->fault = r; g->out_state = GEN_OUT_UNKNOWN; }
    else g->out_state = GEN_OUT_OFF;
    return r;
}
int gen_recover(const struct fpga_ops *o, struct acq_hw_shadow *sh, struct gen_state *g)
{
    int r = gen_force_off(o, sh, g);
    if (!r) g->fault = 0;
    return r;
}
int gen_disable(const struct fpga_ops *o, struct acq_hw_shadow *sh, struct gen_state *g)
{
    uint16_t z[256]; int r; unsigned i;
    if ((r = gen_force_off(o, sh, g))) return r;          /* output disable precedes ANY table modification; an unacknowledged disable leaves the table untouched */
    for (i = 0; i < 256; i++) z[i] = 0;
    if ((r = gen_table_load(o, sh, z, g->cfg.freq01, g->cfg.duty))) {   /* bit1 is already clear in the shadow, so the helper cannot restore it */
        g->fault = r;
        sh->reg6 &= (uint8_t)~(GEN_R6_OUT | GEN_R6_TBL);
        (void)wr(o, ACQ_REG_ARM, sh->reg6);               /* leave table-write mode: best effort, one attempt */
        return r;
    }
    return GEN_OK;
}
int gen_enable(const struct fpga_ops *o, struct acq_hw_shadow *sh, struct gen_state *g)
{
    uint16_t t[256]; int r;
    if (g->fault || g->out_state == GEN_OUT_UNKNOWN) return GEN_ERR_FAULT;
    if (g->cfg.freq01 > gen_max_freq01(g->cfg.type) || g->cfg.duty < 10 || g->cfg.duty > 990) return GEN_ERR_ARG;
    if ((r = gen_table_build(g, g->cfg.type, t))) return r;
    sh->reg6 &= (uint8_t)~GEN_R6_OUT;                                /* shadow: the first table-load write drops bit1 in hardware too */
    if ((r = gen_table_load(o, sh, t, g->cfg.freq01, g->cfg.duty))) { int e = r; g->fault = e; g->out_state = GEN_OUT_UNKNOWN; (void)gen_force_off(o, sh, g); g->fault = e; return e; }
    sh->reg6 |= GEN_R6_OUT;
    if ((r = wr(o, ACQ_REG_ARM, sh->reg6))) {                        /* ambiguous: the write may or may not have reached the FPGA */
        int e = r; g->out_state = GEN_OUT_UNKNOWN; sh->reg6 &= (uint8_t)~GEN_R6_OUT;
        (void)gen_force_off(o, sh, g); g->fault = e; return e;       /* bounded best-effort disable; fault stays latched either way */
    }
    g->cfg.enable = 1; g->out_state = GEN_OUT_ON; return GEN_OK;
}
void gen_clear_fault(struct gen_state *g) { if (g->out_state != GEN_OUT_UNKNOWN) g->fault = 0; }
