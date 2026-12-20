#include "acq_settings.h"
#include "acq_derive.h"
struct dflt { uint16_t off; uint8_t size; uint32_t val; };
static const struct dflt k_def[] = {
#include "acq_settings_tab.inc"
};
static uint32_t rd32(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static void wr(uint8_t *img, unsigned off, unsigned size, uint32_t v) { for (unsigned i = 0; i < size; i++) img[off + i] = (uint8_t)(v >> (8 * i)); }
void acq_settings_defaults(uint8_t img[ACQ_SET_IMG])
{
    for (unsigned i = 0; i < sizeof k_def / sizeof k_def[0]; i++) wr(img, k_def[i].off, k_def[i].size, k_def[i].val);
}
int acq_settings_load(uint8_t img[ACQ_SET_IMG], const uint8_t blob[ACQ_SET_BLOB])
{
    static const uint16_t z8[] = {308, 305, 306, 307, 249, 269, 270, 250, 304, 314, 315, 322, 325, 336, 337, 340, 341, 236};
    if (blob[344] != ACQ_SET_MARK) return 0;
    for (unsigned i = 0; i < 344; i++) img[i] = blob[i];
    img[1] = 1; img[0] = 1;
    wr(img, 32, 4, 0); wr(img, 36, 4, 0); wr(img, 40, 4, 0); wr(img, 44, 4, 0);
    if ((uint8_t)(img[266] - 5u) >= 95u) img[266] = 50;
    for (unsigned i = 0; i < sizeof z8 / sizeof z8[0]; i++) img[z8[i]] = 0;
    img[301] = 255; wr(img, 328, 4, 0); wr(img, 332, 4, 0);
    for (unsigned o = 124; o <= 188; o += 64) {
        uint32_t v = (uint32_t)img[o] | (uint32_t)img[o + 1] << 8;
        if (v - 900u >= 201u) { img[o] = 1000 & 0xFF; img[o + 1] = 1000 >> 8; }
    }
    return 1;
}
void acq_settings_view(const uint8_t *s, struct acq_settings *o)
{
    struct acq_cfg *c = &o->cfg;
    c->mode = s[0]; c->chb_enable = s[2]; c->ring_size = (int32_t)rd32(s + 0x10); c->ring_tail = (int32_t)rd32(s + 0x30); c->ring_head = (int32_t)rd32(s + 0x44);
    c->mult_bits = rd32(s + 0xE4); c->win_first = (uint16_t)(s[0xE0] | s[0xE1] << 8); c->win_last = (uint16_t)(s[0xE2] | s[0xE3] << 8);
    c->flag_ed = s[0xED]; c->flag_ee = s[0xEE]; c->flag_157 = s[0x157]; c->win_a = rd32(s + 0xD8); c->win_b = rd32(s + 0xDC);
    c->trig_wrap = 0x10000u;   /* stock RAM word 0x8009E300 initial value; stock rewrites it at 0x80007334/0x80007360 (U which path the native app must use) */
    o->scale_d0 = (int64_t)((uint64_t)rd32(s + 0xD0) | (uint64_t)rd32(s + 0xD4) << 32); o->rate_d = rd32(s + 0xD0);
    o->trig_en = s[0x42]; o->trig_b16 = s[0x40]; o->trig_level = (int16_t)(s[0x48] | s[0x49] << 8); o->timebase_index = s[0x14]; o->rate_from_image = 1;
}
int acq_apply_config(const struct fpga_ops *o, struct acq_hw_shadow *sh, const struct acq_settings *s, uint32_t W)
{
    uint32_t word, a, b; int r; const struct acq_cfg *c;
    if (!o || !sh || !s) return FPGA_ERR_RANGE;
    c = &s->cfg;
    if ((r = acq_timebase_word(W, s->rate_d, c->chb_enable, &word))) return r;       /* no write issued if unsupported */
    sh->reg2 = acq_reg2_compose(sh->reg2, c);
    if ((r = o->reg_write(ACQ_REG_CTRL2, sh->reg2))) return r;
    if ((r = o->reg_write(ACQ_REG_TBASE, word))) return r;
    if ((r = acq_write_trigger(o, s->trig_en, s->trig_b16, s->trig_level))) return r;
    a = c->chb_enable == 1 ? c->win_a << 1 : c->win_a; b = c->chb_enable == 1 ? c->win_b << 1 : c->win_b;
    if ((r = o->reg_write(ACQ_REG_WIN_A, a + 0x400u)) || (r = o->reg_write(ACQ_REG_WIN_B, b + 0x400u))) return r;
    if ((r = o->reg_write(ACQ_REG_CMD, ACQ_CMD_REG2_A))) return r;
    return o->reg_write(ACQ_REG_CMD, ACQ_CMD_REG2_B);
}
int acq_settings_refresh(uint8_t img[ACQ_SET_IMG], struct acq_derive_ram *ram, struct acq_derive_notes *nt)
{
    int e; uint64_t tb;
    if (img[1] != 1 && img[1] != 4 && img[1] != 5) return 0;     /* stock handler returns immediately */
    if (img[2] == 0) { img[0x40] = 0; img[0x12E] = 0; }
    e = acq_derive(img, ram, nt);
    tb = (uint64_t)rd32(img + 0x18) | (uint64_t)rd32(img + 0x1C) << 32;
    if (img[0] != 0) img[0xF5] = (img[2] == 0 && (int64_t)ram->w16 - (int64_t)tb >= 0) ? 1 : 0;
    img[0xE8] = 1; img[0xEA] = img[0xED] == 0; img[0x133] = 1;
    return e;
}
