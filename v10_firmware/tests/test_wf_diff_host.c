/* FW-DEV-03: differential test of the copy-free spike filter in wf_rows() (new) against the FW-DEV-02 implementation (wf_rows_old, verbatim from commit 4ca6655) on random and structured records. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "wf.h"
static void wf_rows_old(const struct wf_win *w, struct wf_rec *r)
{
    uint8_t tmx[WF_COLS], tmn[WF_COLS]; unsigned x; uint8_t prev_hi = 0xFF, prev_lo = 0;   /* r6 / r5 of the stock routine */
    if (wf_valid_window(w)) return;
    if ((unsigned)w->last - w->first >= 50u) {                                                    /* 0x8001237C */
        for (x = w->first; x <= w->last; x++) { tmx[x] = r->rmax[x]; tmn[x] = r->rmin[x]; }
        for (x = w->first + 1u; (int)x <= (int)w->last - 1; x++) {
            int mx = tmx[x], mn = tmn[x], p, nx;
            if (mx - mn >= 15) continue;
            p = tmx[x - 1]; nx = tmx[x + 1];
            if (mx > p && nx < mx && (unsigned)(nx - p + 9) < 19u && mx - p < 25 && mx - nx < 25) mx = (p + nx) >> 1;
            p = tmn[x - 1]; nx = tmn[x + 1];
            if (mn < p && mn < nx && (unsigned)(nx - p + 9) < 19u && p - mn < 25 && nx - mn < 25) mn = (p + nx) >> 1;
            if (mx == mn) { if (mx < 255) mx++; } else if (mx < mn) mx = mn;
            r->rmax[x] = (uint8_t)mx; r->rmin[x] = (uint8_t)mn;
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

static uint32_t rs = 12345; static unsigned rnd(void) { rs = rs * 1664525u + 1013904223u; return rs >> 8; }
int main(void)
{
    static struct wf_rec a, b; struct wf_win w; unsigned it, x, bad = 0, wide = 0;
    for (it = 0; it < 20000; it++) {
        unsigned first = rnd() % 300, span = (it & 1) ? 50 + rnd() % 250 : rnd() % 60, kind = rnd() % 4;
        memset(&a, 0, sizeof a); memset(&w, 0, sizeof w);
        w.first = (uint16_t)first; w.last = (uint16_t)(first + span > 299 ? 299 : first + span); w.mode = (uint8_t)(rnd() % 3 == 0 ? 0 : 1); w.voff[0] = (int)(rnd() % 61) - 30; w.voff[1] = (int)(rnd() % 61) - 30;
        a.chan = (uint8_t)(rnd() & 1);
        for (x = 0; x < 300; x++) {
            unsigned base = 40 + rnd() % 150, spread = kind == 0 ? rnd() % 40 : kind == 1 ? rnd() % 6 : kind == 2 ? 0 : rnd() % 20;
            if (kind == 2) base = 100 + (rnd() % 3) * 8;                                   /* smooth with small steps: exercises the averaging branches */
            a.rmin[x] = (uint8_t)(base > 255 ? 255 : base); a.rmax[x] = (uint8_t)(base + spread > 255 ? 255 : base + spread);
            if (rnd() % 11 == 0) { a.rmax[x] = (uint8_t)(a.rmax[x] + (rnd() % 30)); a.rmin[x] = (uint8_t)(a.rmin[x] > 20 ? a.rmin[x] - rnd() % 20 : a.rmin[x]); }
        }
        memcpy(&b, &a, sizeof a);
        wf_rows_old(&w, &a); wf_rows(&w, &b);
        if (memcmp(&a, &b, sizeof a)) bad++;
        if ((unsigned)w.last - w.first >= 50u) wide++;
    }
    printf("wf_rows differential: 20000 cases (%u with the spike filter active), %u mismatches%s\n", wide, bad, bad ? "" : ", 0 failures");
    if (bad) printf("FAIL: %u mismatches, 1 failures\n", bad);
    return bad != 0;
}
