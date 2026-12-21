#include "acq_trig.h"
static uint32_t g32(const uint8_t *s, unsigned o) { return (uint32_t)s[o] | (uint32_t)s[o + 1] << 8 | (uint32_t)s[o + 2] << 16 | (uint32_t)s[o + 3] << 24; }
void acq_timer_set(struct acq_timer *t, uint32_t now, uint32_t units) { t->start = now; t->ticks = 3u * units; }
int acq_timer_expired(struct acq_timer *t, uint32_t now)
{
    if (t->ticks <= t->start - now) { t->start = now; return 1; }
    return 0;
}
void acq_trig_init(struct acq_trig *t)
{
    t->t_fill.start = t->t_roll.start = t->t_to.start = t->t_sig.start = 0; t->t_fill.ticks = t->t_roll.ticks = t->t_to.ticks = t->t_sig.ticks = 0;
    t->sig = t->toggle = 0; t->prev_pos = 0; t->armed_count = t->trig_count = 0;
}
static float b2f(uint32_t u) { union { float f; uint32_t u; } x; x.u = u; return x.f; }
static int f2u(float f, uint32_t *o) { if (!(f < 4294967040.0f)) return -1; *o = f > 0.0f ? (uint32_t)f : 0u; return 0; }
static int f2s(float f, int32_t *o) { if (!(f < 2147483520.0f && f > -2147483520.0f)) return -1; *o = (int32_t)f; return 0; }
static int wr(const struct fpga_ops *o, uint8_t r, uint32_t v) { return o->reg_write(r, v); }
static int reg2_bit(const struct fpga_ops *o, struct acq_hw_shadow *sh, uint8_t mask, unsigned shift, unsigned v)
{
    sh->reg2 = (uint8_t)((sh->reg2 & ~mask) | (uint8_t)(v << shift));
    return wr(o, ACQ_REG_CTRL2, sh->reg2);
}
int acq_sel_ch(const struct fpga_ops *o, struct acq_hw_shadow *sh, unsigned ch)   /* 0x8000F238(ch): reg2 bit4 <- ch, then command 0x08 */
{
    int r = reg2_bit(o, sh, 0x10, 4, ch ? 1u : 0u);
    return r ? r : wr(o, ACQ_REG_CMD, 8);
}
static int sel_ch(const struct fpga_ops *o, struct acq_hw_shadow *sh, const uint8_t *s)   /* 0x8000F238: reg2 bit4 <- channel select, then command 0x08 */
{
    int r = reg2_bit(o, sh, 0x10, 4, (s[0x40] && s[2]) ? 1u : 0u);
    return r ? r : wr(o, ACQ_REG_CMD, 8);
}
static int sig_update(struct acq_trig *t, const uint8_t *s, const struct fpga_ops *o, struct acq_hw_shadow *sh, uint32_t now)
{
    uint32_t v; int r;
    if (s[1] == 4 || !acq_timer_expired(&t->t_sig, now)) return 0;
    if ((r = sel_ch(o, sh, s)) || (r = o->reg_read(0x12, &v))) return r;
    int32_t hi = (int32_t)((v >> 8) & 255), lo = (int32_t)(v & 255);
    if (hi - lo <= 25) t->sig = 0;
    else if (!s[0x43]) t->sig = 1;
    else { int32_t lvl = (int16_t)((uint16_t)s[0x48] | (uint16_t)s[0x49] << 8); t->sig = (lvl > lo && hi > lvl); }
    return 0;
}
int acq_trig_tick(struct acq_trig *t, uint8_t *s, struct acq_settings *set, uint32_t clk_w, const struct fpga_ops *o, struct acq_hw_shadow *sh, uint32_t now, unsigned *ev)
{
    int r; unsigned e = 0;
    if (!t || !s || !set || !o || !sh) return FPGA_ERR_RANGE;
    if (ev) *ev = 0;
    if ((r = sig_update(t, s, o, sh, now))) return r;
    if (s[0] != 0 && s[0xE8] != 0) {                                               /* settings refreshed while running: restart */
        if ((r = wr(o, ACQ_REG_CMD, 2))) return r;
        s[0xE8] = 0; s[0xE9] = 1; s[0xEC] = 0;
        if (s[1] != 4) { if ((r = sel_ch(o, sh, s))) return r; acq_timer_set(&t->t_sig, now, 500000u); }
    }
    switch (s[0xEC]) {
    case 0:
        if (s[0] == 0) break;
        if (s[0xED] == 1) {                                                          /* 0x8001B4A4: roll start */
            s[0xE0] = 0x2B; s[0xE1] = 0x01; s[0xEE] = 0; acq_timer_set(&t->t_roll, now, 50000u); t->prev_pos = 0; s[0xEC] = 3;
            if ((r = acq_apply_config(o, sh, set, clk_w))) return r;
            s[0xEB] = 0; t->armed_count++; e |= ACQ_EV_ARMED;
            break;
        }
        if (s[0xE9] == 0) break;
        if ((r = acq_apply_config(o, sh, set, clk_w))) return r;
        {
            uint64_t d = (uint64_t)g32(s, 0xD0) | (uint64_t)g32(s, 0xD4) << 32; int64_t tb = (int64_t)((uint64_t)g32(s, 0x18) | (uint64_t)g32(s, 0x1C) << 32);
            uint64_t p = (uint64_t)g32(s, 0xD8) * (tb < 100000 ? 2000000ull : 1200000ull);
            uint32_t q = (d == 0) ? 0u : (uint32_t)((int64_t)p / (int64_t)d);          /* stock 0x800005D0: signed 64-bit divide, 0 for a zero divisor */
            acq_timer_set(&t->t_fill, now, q);
        }
        s[0xEC] = 1; s[0xEB] = 0; t->armed_count++; e |= ACQ_EV_ARMED;
        break;
    case 1:
        if (!acq_timer_expired(&t->t_fill, now)) break;
        acq_timer_set(&t->t_to, now, (s[0xEA] != 0 || s[1] == 5) ? 5000u : (t->sig ? 500000u : 200000u));
        s[0xEC] = 2; s[0xEA] = 0;
        if ((r = acq_cmd_start(o))) return r;
        break;
    case 2: {
        int b0 = 0, b1;
        if ((r = acq_status(o, &b0, &b1))) return r;
        if (b0) {
            int32_t pos; struct acq_cfg c = set->cfg;
            if ((r = acq_get_trigger_pos(o, &c, &pos))) return r;
            s[0x44] = (uint8_t)pos; s[0x45] = (uint8_t)(pos >> 8); s[0x46] = (uint8_t)(pos >> 16); s[0x47] = (uint8_t)(pos >> 24);
            s[0xEC] = 0; s[0xE9] = 0; s[0x13F] = 0;
            if (s[0] == 2) s[0] = 0;
            t->toggle = (uint8_t)!t->toggle; t->trig_count++; e |= ACQ_EV_TRIGGERED;
            if (s[0] == 0) e |= ACQ_EV_STOPPED;
            if ((r = reg2_bit(o, sh, 0x80, 7, t->toggle))) return r;
            break;
        }
        if (s[0x41] == 0) {
            if (s[0] == 2) break;
            if (acq_timer_expired(&t->t_to, now)) { if ((r = acq_cmd_force_trigger(o))) return r; e |= ACQ_EV_FORCED; break; }
        }
        if (s[0] == 0 && s[0x157] != 0) { if ((r = wr(o, ACQ_REG_CMD, 2))) return r; s[0xEC] = 0; e |= ACQ_EV_STOPPED; }
        break; }
    case 3: {                                                                         /* 0x8001B3B8 */
        if (s[0] == 0) { if ((r = wr(o, ACQ_REG_CMD, 2))) return r; s[0xEC] = 0; e |= ACQ_EV_STOPPED; break; }
        if (!acq_timer_expired(&t->t_roll, now)) break;
        acq_timer_set(&t->t_roll, now, 60000u);
        if ((r = acq_cmd_force_trigger(o))) return r;
        {
            struct acq_cfg c = set->cfg; int32_t pos; uint32_t r4, f_u, sb, e0; float fm = b2f(g32(s, 0xE4)); int64_t s8 = (int64_t)((uint64_t)g32(s, 8) | (uint64_t)g32(s, 0xC) << 32); int64_t half = s8 / 2;
            if ((r = acq_get_trigger_pos(o, &c, &pos))) return r;
            r4 = (uint32_t)pos;
            if (f2u(fm, &f_u)) return ACQ_TRIG_ERR_ROLL;
            sb = (f_u ? r4 / f_u : 0u) * f_u;
            { uint32_t h = sb - (uint32_t)half; s[0x44] = (uint8_t)h; s[0x45] = (uint8_t)(h >> 8); s[0x46] = (uint8_t)(h >> 16); s[0x47] = (uint8_t)(h >> 24); }
            if (s[0xEE] == 0) {
                if (s8 - (int64_t)r4 < 0 || r4 < t->prev_pos) { s[0xEE] = 1; s[0xE0] = 0; s[0xE1] = 0; }
                else {
                    if (r4 <= 20u) e0 = 299u;
                    else { float q = (float)(r4 - 20u) / fm; if (f2u(299.0f - q, &e0)) return ACQ_TRIG_ERR_ROLL; }
                    s[0xE0] = (uint8_t)e0; s[0xE1] = (uint8_t)(e0 >> 8);
                    { int32_t v; uint32_t e0h = e0 & 0xFFFFu; if (f2s(((float)(int32_t)(299 - (int32_t)e0h)) * fm - (float)half, &v)) return ACQ_TRIG_ERR_ROLL; s[0x44] = (uint8_t)v; s[0x45] = (uint8_t)(v >> 8); s[0x46] = (uint8_t)(v >> 16); s[0x47] = (uint8_t)(v >> 24); }
                }
            }
            t->prev_pos = r4;
        }
        e |= ACQ_EV_FORCED | ACQ_EV_ROLL;
        break; }
    default: break;
    }
    { uint32_t tw = set->cfg.trig_wrap; uint8_t rf = set->rate_from_image; acq_settings_view(s, set); set->cfg.trig_wrap = tw; set->rate_from_image = rf; }
    if (ev) *ev = e;
    return 0;
}
