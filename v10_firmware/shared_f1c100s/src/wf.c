#include "wf.h"
#include "acq_ctrl.h"
static int mulf(uint32_t n, uint32_t fb, uint32_t *o) { if (!n) { *o = 0; return (fb >> 31) || ((fb >> 23) & 0xFFu) == 0 || ((fb >> 23) & 0xFFu) == 0xFFu ? WF_ERR_FLOAT : 0; } return acq_f32_mul_trunc_u32(n, fb, o); }
int wf_valid_window(const struct wf_win *w) { return (w && w->last >= w->first && w->last < WF_COLS) ? WF_OK : WF_ERR_RANGE; }
int wf_cols_from_buffer(const struct wf_win *w, const uint8_t *src, uint32_t n_valid, struct wf_rec *r)
{
    uint32_t pos, k = 1, prev, cur, n; unsigned x;
    if (!w || !src || !r || wf_valid_window(w)) return WF_ERR_RANGE;
    if (mulf(w->first, w->fm_bits, &pos)) return WF_ERR_FLOAT;
    pos &= 0xFFFFu;                                                           /* stock: lsl #16 / lsr #16 on the first source index only (0x80007E3C) */
    if (mulf(0, w->fm_bits, &prev)) return WF_ERR_FLOAT;
    /* pass 1: validate the whole span before writing anything (a column must never be built from bytes the capture did not deliver) */
    { uint32_t p = pos, pv = prev;
      for (x = w->first; x <= w->last; x++, k++) {
          if (mulf(k, w->fm_bits, &cur)) return WF_ERR_FLOAT;
          n = cur - pv; pv = cur;
          if (p >= n_valid || (n > 1u && n > n_valid - p)) return WF_ERR_SPAN;
          p += n;
      } }
    k = 1;
    for (x = w->first; x <= w->last; x++, k++) {
        uint8_t mx, mn; uint32_t i;
        (void)mulf(k, w->fm_bits, &cur); (void)mulf(k - 1u, w->fm_bits, &prev);
        n = cur - prev;
        mx = mn = src[pos];
        for (i = 1; i < n; i++) { uint8_t v = src[pos + i]; if (v > mx) mx = v; if (v < mn) mn = v; }   /* unsigned byte compares, as stock (movhi/movlo) */
        r->rmax[x] = mx; r->rmin[x] = mn;
        pos += n;
    }
    return WF_OK;
}
int wf_cols_from_maxmin(const struct wf_win *w, const uint8_t *p0, const uint8_t *p1, struct wf_rec *a, struct wf_rec *b)
{
    unsigned x;
    if (!w || !p0 || !a || wf_valid_window(w) || (w->chb && (!p1 || !b))) return WF_ERR_RANGE;
    if (!w->chb && w->s1 == 5 && !p1 && !w->cal_pass_flag) return WF_ERR_RANGE;
    for (x = w->first; x <= w->last; x++) {
        unsigned i = 2u * (x - w->first);
        if (w->chb) { a->rmin[x] = p1[i]; a->rmax[x] = p1[i + 1]; b->rmin[x] = p0[i]; b->rmax[x] = p0[i + 1]; }   /* stock 0x80011C38: CH-A from the SECOND pass, CH-B from the first */
        else {
            const uint8_t *s = (w->s1 == 5 && !w->cal_pass_flag) ? p1 : p0;
            a->rmin[x] = s[i]; a->rmax[x] = s[i + 1];
        }
    }
    return WF_OK;
}
void wf_rows(const struct wf_win *w, struct wf_rec *r)
{
    unsigned x; uint8_t prev_hi = 0xFF, prev_lo = 0;   /* r6 / r5 of the stock routine */
    if (wf_valid_window(w)) return;
    if ((unsigned)w->last - w->first >= 50u) {                                                    /* 0x8001237C */
        int pmx = r->rmax[w->first], pmn = r->rmin[w->first];                                      /* FW-DEV-03: the stock pass reads the ORIGINAL neighbours; x-1 is carried in locals and x+1 is still unmodified, so the two 320-byte copies are not needed (stack -640 B, identical results) */
        for (x = w->first + 1u; (int)x <= (int)w->last - 1; x++) {
            int mx = r->rmax[x], mn = r->rmin[x], p, nx, omx = mx, omn = mn;
            if (mx - mn >= 15) { pmx = omx; pmn = omn; continue; }
            p = pmx; nx = r->rmax[x + 1];
            if (mx > p && nx < mx && (unsigned)(nx - p + 9) < 19u && mx - p < 25 && mx - nx < 25) mx = (p + nx) >> 1;
            p = pmn; nx = r->rmin[x + 1];
            if (mn < p && mn < nx && (unsigned)(nx - p + 9) < 19u && p - mn < 25 && nx - mn < 25) mn = (p + nx) >> 1;
            if (mx == mn) { if (mx < 255) mx++; } else if (mx < mn) mx = mn;
            r->rmax[x] = (uint8_t)mx; r->rmin[x] = (uint8_t)mn; pmx = omx; pmn = omn;
        }
    }
    r->stat_max = 0; r->stat_min = 0xFF;                                                          /* 0x8001204C */
    for (x = w->first; x <= w->last; x++) {
        int mx = r->rmax[x], mn = r->rmin[x], d, raw_max = mx;
        if (w->mode == 0) {
            int32_t o = w->voff[r->chan ? 1 : 0]; int32_t t;
            t = mx + o; mx = t > 254 ? 254 : (t < 1 ? 1 : (t & 0xFF));
            t = mn + o; mn = t > 254 ? 254 : (t < 1 ? 1 : (t & 0xFF));
        }
        if (mx == mn && mx < 254) mx = (mx + 1) & 0xFF;
        d = (mx - mn) & 0xFF;
        if (d - 9 >= 0 && d - 9 < 10) { mx = (mx - 4) & 0xFF; mn = (mn + 4) & 0xFF; }
        else if (d - 7 >= 0 && d - 7 < 2) { mx = (mx - 3) & 0xFF; mn = (mn + 3) & 0xFF; }
        else if (d >= 5) { mx = (mx - 2) & 0xFF; mn = (mn + 2) & 0xFF; }
        else if (d >= 3) { mx = (mx - 1) & 0xFF; mn = (mn + 1) & 0xFF; }
        if (mn > prev_hi) mn = prev_hi;
        if (mx < prev_lo) mx = prev_lo;
        r->row_lo[x] = (uint8_t)(255 - mn); r->row_hi[x] = (uint8_t)(255 - mx);
        prev_hi = (uint8_t)mx; prev_lo = (uint8_t)mn;
        if (w->mode != 0) { if (r->stat_max < mx) r->stat_max = (uint8_t)mx; if (r->stat_min > mn) r->stat_min = (uint8_t)mn; }
        else { if (r->stat_max < raw_max) r->stat_max = (uint8_t)raw_max; if (r->stat_min > r->rmin[x]) r->stat_min = r->rmin[x]; }
    }
}
