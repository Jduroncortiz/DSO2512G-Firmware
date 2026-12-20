#include "keypad.h"
void kp_init(struct kp *k) { k->st = k->key = k->cnt = k->st2 = k->b4 = k->ev = k->f6 = 0; k->cnt_c = 0; k->z2cc = 0; }
uint32_t kp_any(const struct fe_pd *p)
{
    uint32_t v = p->rd(p->ctx);
    if (v & 0x800u) return 1;
    return (v & 0x1000u) ? 2u : 0u;
}
uint32_t kp_scan(struct fe_state *f, const struct fe_pd *p, const struct kp_hw *h)
{
    if (!kp_any(p)) return 0;                                      /* 0x800126A0: nothing pressed -> no scan, word untouched */
    uint32_t w = 0x01u;
    for (uint32_t step = 2; step <= 9; step++) {
        f->word = (f->word | 0xFFu) & ~w; w = (w << 1) & 0xFFu;
        fe_shift_out(p, f->word);
        h->delay(h->ctx, 10);
        uint32_t v = p->rd(p->ctx), r;
        if (v & 0x800u) r = 1; else r = (v & 0x1000u) ? 2u : 0u;
        if (r) { f->word &= ~0xFFu; fe_shift_out(p, f->word); return ((r << 3) - 8 + step) & 0xFFu; }
    }
    f->word &= ~0xFFu; fe_shift_out(p, f->word);
    return 0;
}
static uint32_t pe11(const struct kp_hw *h) { return (h->pe_rd(h->ctx) & 0x800u) ? 1u : 0u; }
void kp_step(struct kp *k, struct fe_state *f, const struct fe_pd *p, const struct kp_hw *h, uint8_t *img, int timer_expired)
{
    uint32_t a;
    if (!timer_expired) return;
    switch (k->st) {
    case 0:
        a = kp_scan(f, p, h); k->key = (uint8_t)a;
        if (a) { k->cnt = 0; k->st = 1; k->z2cc = 0; }
        else { k->f6 = 1; img[0x140] = 1; k->cnt_c = 0; }
        return;
    case 1:
        k->cnt++; a = kp_any(p);
        if (img[0x131] == 0 && img[1] == 1 && (k->key == 0x10 || k->key == 0x11 || k->key == 8 || k->key == 6)) {
            k->st = 0; k->ev = (uint8_t)(k->key + (pe11(h) ? 0x40 : 0)); img[0xEB] = 1;
            k->cnt_c++; if (k->cnt_c == 10) img[0x140] = 0;
            if (k->f6) { h->beep(h->ctx, 0x14); k->f6 = 0; }
            return;
        }
        if (a == 0) { k->st = 2; k->ev = (uint8_t)(k->key + (pe11(h) ? 0x40 : 0)); h->beep(h->ctx, 0x32); return; }
        if (k->cnt <= 0x32) return;
        k->st = 3; k->ev = (uint8_t)((k->key + (pe11(h) ? 0x40 : 0)) | 0x80); h->beep(h->ctx, 0x50);
        return;
    case 2: k->cnt = (uint8_t)(k->cnt + 1); if (k->cnt <= 2) return; k->st = 0; return;
    case 3: if (kp_any(p)) return; k->st = 0; return;
    default: return;
    }
}
uint32_t kp_get_event(struct kp *k, uint8_t *img)
{
    uint32_t e = k->ev; k->ev = 0;
    if (!e) return 0;
    if (img[0x142]) { img[0x142] = 0; return 0; }
    return e;
}
