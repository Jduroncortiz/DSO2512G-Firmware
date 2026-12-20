/* V10-R13: native waveform column pipeline == stock 0x8001204C/0x8001237C, 0x80007DF8, 0x80011B34 (Unicorn-model vectors); plus refusal checks. NOT hardware validated. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "wf.h"
static int fails, checks;
#define CK(c) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); } } while (0)
static char *tok(char **p) { char *s = *p; while (**p && **p != ' ' && **p != '\n') (*p)++; if (**p) *(*p)++ = 0; return s; }
static void hex(const char *s, uint8_t *o, unsigned n) { for (unsigned i = 0; i < n; i++) { unsigned v; sscanf(s + 2 * i, "%2x", &v); o[i] = (uint8_t)v; } }
static void unpack(struct wf_rec *r, const uint8_t *rec) { r->chan = rec[0]; r->stat_max = rec[4]; r->stat_min = rec[5]; memcpy(r->row_lo, rec + 6, 300); memcpy(r->row_hi, rec + 0x132, 300); memcpy(r->rmax, rec + 0x25E, 300); memcpy(r->rmin, rec + 0x38A, 300); }
static int same(const struct wf_rec *r, const uint8_t *rec) { return r->stat_max == rec[4] && r->stat_min == rec[5] && !memcmp(r->row_lo, rec + 6, 300) && !memcmp(r->row_hi, rec + 0x132, 300) && !memcmp(r->rmax, rec + 0x25E, 300) && !memcmp(r->rmin, rec + 0x38A, 300); }
int main(void)
{
    static char ln[40000]; static uint8_t in[0x4B6], out[0x4B6], a[7100], b[7100], t0[600], t1[600], p0[700], p1[700], oa[600], ob[600];
    int nrows = 0, ndeci = 0, nmm = 0; FILE *f = fopen("tests/vectors/r13_wf_vectors.txt", "r");
    if (!f) { puts("no vectors"); return 1; }
    while (fgets(ln, sizeof ln, f)) {
        char *p = ln; char *kind = tok(&p); struct wf_win w; struct wf_rec ra, rb;
        memset(&w, 0, sizeof w); memset(&ra, 0, sizeof ra); memset(&rb, 0, sizeof rb);
        if (!strcmp(kind, "ROWS")) {
            w.mode = (uint8_t)atoi(tok(&p)); w.first = (uint16_t)atoi(tok(&p)); w.last = (uint16_t)atoi(tok(&p)); w.voff[0] = atoi(tok(&p)); w.voff[1] = atoi(tok(&p)); atoi(tok(&p));
            hex(tok(&p), in, 0x4B6); hex(tok(&p), out, 0x4B6); unpack(&ra, in); wf_rows(&w, &ra); CK(same(&ra, out)); nrows++;
        } else if (!strcmp(kind, "DECI")) {
            unsigned s2 = (unsigned)atoi(tok(&p)); unsigned need; w.chb = (uint8_t)(s2 == 1); w.first = (uint16_t)atoi(tok(&p)); w.last = (uint16_t)atoi(tok(&p)); w.fm_bits = (uint32_t)strtoul(tok(&p), 0, 10);
            char *ah = tok(&p), *bh = tok(&p); need = (unsigned)strlen(ah) / 2; hex(ah, a, need); hex(bh, b, need);
            hex(tok(&p), t0, 600); hex(tok(&p), t1, 600); hex(tok(&p), oa, 600); hex(tok(&p), ob, 600);
            memcpy(ra.rmax, t0, 300); memcpy(ra.rmin, t0 + 300, 300); memcpy(rb.rmax, t1, 300); memcpy(rb.rmin, t1 + 300, 300);
            CK(wf_cols_from_buffer(&w, a, need, &ra) == WF_OK); if (s2 == 1) CK(wf_cols_from_buffer(&w, b, need, &rb) == WF_OK);
            CK(!memcmp(ra.rmax, oa, 300) && !memcmp(ra.rmin, oa + 300, 300)); CK(!memcmp(rb.rmax, ob, 300) && !memcmp(rb.rmin, ob + 300, 300));
            if (ndeci == 0) { /* source too short: refused, outputs untouched */
                struct wf_rec z; memset(&z, 0x5A, sizeof z); CK(wf_cols_from_buffer(&w, a, 1, &z) == WF_ERR_SPAN); CK(z.rmax[w.first] == 0x5A && z.rmin[w.last] == 0x5A);
            }
            ndeci++;
        } else if (!strcmp(kind, "MAXM")) {
            w.s1 = (uint8_t)atoi(tok(&p)); w.chb = (uint8_t)(atoi(tok(&p)) != 0); w.cal_pass_flag = (uint8_t)atoi(tok(&p)); w.first = (uint16_t)atoi(tok(&p)); w.last = (uint16_t)atoi(tok(&p));
            { unsigned n = 2u * (w.last - w.first + 1u); hex(tok(&p), p0, n); hex(tok(&p), p1, n); }
            hex(tok(&p), t0, 600); hex(tok(&p), t1, 600); hex(tok(&p), oa, 600); hex(tok(&p), ob, 600);
            memcpy(ra.rmax, t0, 300); memcpy(ra.rmin, t0 + 300, 300); memcpy(rb.rmax, t1, 300); memcpy(rb.rmin, t1 + 300, 300);
            CK(wf_cols_from_maxmin(&w, p0, p1, &ra, &rb) == WF_OK);
            CK(!memcmp(ra.rmax, oa, 300) && !memcmp(ra.rmin, oa + 300, 300)); CK(!memcmp(rb.rmax, ob, 300) && !memcmp(rb.rmin, ob + 300, 300)); nmm++;
        }
    }
    fclose(f);
    { struct wf_win w = { 5, 3, 0x3F800000u, 1, 0, 1, 0, { 0, 0 } }; struct wf_rec r; memset(&r, 0, sizeof r); CK(wf_cols_from_buffer(&w, a, 100, &r) == WF_ERR_RANGE); w.first = 0; w.last = 300; CK(wf_valid_window(&w) == WF_ERR_RANGE); }
    printf("R13 waveform: %d row, %d decimation, %d envelope vectors; %d checks, %d failures\n", nrows, ndeci, nmm, checks, fails);
    return fails != 0;
}
