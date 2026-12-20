#include "ctl_keys.h"
static uint32_t g32(const uint8_t *s, unsigned o) { return s[o] | (uint32_t)s[o + 1] << 8 | (uint32_t)s[o + 2] << 16 | (uint32_t)s[o + 3] << 24; }
static uint64_t g64(const uint8_t *s, unsigned o) { return g32(s, o) | (uint64_t)g32(s, o + 4) << 32; }
static void p32(uint8_t *s, unsigned o, uint32_t v) { s[o] = (uint8_t)v; s[o + 1] = (uint8_t)(v >> 8); s[o + 2] = (uint8_t)(v >> 16); s[o + 3] = (uint8_t)(v >> 24); }
static void p64(uint8_t *s, unsigned o, uint64_t v) { p32(s, o, (uint32_t)v); p32(s, o + 4, (uint32_t)(v >> 32)); }
static void clamp20(uint8_t *s, int64_t cur, int64_t L, int64_t U)       /* stock: if cur < L -> L; else if U < cur -> U (signed 64-bit) */
{
    if (cur < L) p64(s, 0x20, (uint64_t)L); else if (U < cur) p64(s, 0x20, (uint64_t)U);
}
static int32_t half32(int32_t v) { return (int32_t)((v + (int32_t)((uint32_t)v >> 31)) >> 1); }
void ctl_main_key(uint8_t *s, uint32_t key, const struct ctl_hooks *h)
{
    uint8_t s131 = s[0x131], s1 = s[1], s2 = s[2], f9 = s[0xF9];
    uint64_t tb = g64(s, 0x18);
    int64_t L = (int64_t)(tb * (uint64_t)(int64_t)-6000), U = (int64_t)(tb * 6000u);
    int64_t d = (int64_t)(g64(s, 0x20) - g64(s, 0x28));
    uint64_t posA = g64(s, 0x58), posB = g64(s, 0x98);
    if (key == 0xF) {
        if (!(s131 & 1)) {
            s[0] = s[0] ? 0 : 1; s[0x13F] = 0;
            if (s[0]) {
                int64_t cur = (int64_t)tb < 200000000LL ? d : 0;
                p64(s, 0x20, (uint64_t)cur); clamp20(s, cur, L, U); p64(s, 0x28, 0);
            } else {
                p64(s, 0xC0, posB); p64(s, 0x80, posA); s[0x136] = s[0x48]; s[0x137] = s[0x49];
            }
            p32(s, 0x88, 0); p32(s, 0xC8, 0);
        }
    } else if (key == 3) {
        if (s1 == 1 && s[0xED] == 0) {
            s[0] = 2; s[0x13F] = 0; s[0xE8] = 1;
            p64(s, 0x20, (uint64_t)d); p64(s, 0x28, 0); clamp20(s, d, L, U);
            p32(s, 0x88, 0); p32(s, 0xC8, 0); p64(s, 0xC0, posB); p64(s, 0x80, posA);
            if (s[0x43] == 0) {
                if (s[0x40] != 0 && s2 != 0) {
                    int32_t v = (int32_t)g32(s, 0x90); if (s[0xB4]) v = half32(v);
                    p64(s, 0xA0, (uint64_t)(int64_t)v); if (h && h->derive) h->derive(h->ctx);
                } else {
                    int32_t v = (int32_t)g32(s, 0x4C); if (s[0x74]) v = half32(v);
                    p64(s, 0x60, (uint64_t)(int64_t)v); if (h && h->derive) h->derive(h->ctx);
                }
            }
            s[0x136] = s[0x48]; s[0x137] = s[0x49];
        }
    } else if (key == 9) {
        if (s1 == 1 && f9 == 0) s[0x130] = s[0x130] ? 0 : 1;
    } else if (key == 5) {
        if (s2 == 1 && !(s131 & 1)) {
            s[0x12E] = s[0x12E] ? 0 : 1;
            if (h && h->popup) h->popup(h->ctx, s[0x12E] ? CTL_POPUP_CH2 : CTL_POPUP_CH1);
        }
        if (s2 == 1) return;                                  /* stock pops without the closing clear (s[2] != 0 there anyway) */
    } else if (key == 0x85) {
        p64(s, 0x20, 0); p64(s, 0x28, 0);
        if (s2 == 0) { s[2] = 1; if (s[0x14] == 2) s[0x14] = 3; }
        else if (f9 == 0) { s[2] = 0; if (h && h->set_b17) h->set_b17(h->ctx, 0); }
        if (s[0] != 1) { s[0] = 1; s[0x13F] = 0; }
    }
    if (s[2] == 0) { s[0x40] = 0; s[0x12E] = 0; }
}
int64_t ctl_pos_limit_uv(int32_t v)
{
    if (v < 100000) { int32_t q = v ? 100000 / v : 0; return q ? 800000 / q : 0; }
    { int32_t hi = (int32_t)(((int64_t)0x14F8B589 * v) >> 32); int32_t q = (hi >> 13) - (hi >> 31); return (int64_t)q * 800000; }   /* stock mul-high /100000 */
}
