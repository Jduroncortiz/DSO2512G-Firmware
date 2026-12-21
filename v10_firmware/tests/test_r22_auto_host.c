/* R22: native AUTO decision logic (auto_setup.c) against vectors from Unicorn runs of the stock dispatcher 0x8000577C (tests/emu_diff_r22_auto.py), plus failure-path checks. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "auto_setup.h"
struct env { char log[4096]; uint32_t mask, ctr; uint8_t ext[4]; unsigned nx; uint8_t ra[2], rb[2]; int fail_at, calls; };
static void lg(struct env *e, const char *f, unsigned a, unsigned b) { char t[40]; size_t l = strlen(e->log); if (l) strcat(e->log, ";"); snprintf(t, sizeof t, f, a, b); strcat(e->log, t); }
static int fl(struct env *e) { return e->fail_at && ++e->calls == e->fail_at; }
static int h_sel(void *c, unsigned ch) { struct env *e = c; if (fl(e)) return -1; lg(e, "S%u", ch, 0); return 0; }
static int h_ext(void *c, uint8_t *hi, uint8_t *lo) { struct env *e = c; if (fl(e)) return -1; *hi = e->ext[e->nx * 2]; *lo = e->ext[e->nx * 2 + 1]; if (e->nx < 1) e->nx++; lg(e, "R", 0, 0); return 0; }
static int h_ctr(void *c, uint32_t *v) { struct env *e = c; if (fl(e)) return -1; *v = e->ctr; lg(e, "C", 0, 0); return 0; }
static int h_trg(void *c) { struct env *e = c; if (fl(e)) return -1; lg(e, "T", 0, 0); return 0; }
static void h_ts(void *c, unsigned id, uint32_t u) { lg(c, "t%u", id, 0); strcat(((struct env *)c)->log, ""); { char t[16]; snprintf(t, sizeof t, ":%x", u); strcat(((struct env *)c)->log, t); } }
static int h_te(void *c, unsigned id) { struct env *e = c; lg(e, "X%u", id, 0); return (e->mask >> id) & 1; }
static void h_rf(void *c, unsigned a) { lg(c, "F%u", a, 0); }
static void h_rec(void *c, unsigned ch, uint8_t *b4, uint8_t *b5) { struct env *e = c; *b4 = ch ? e->rb[0] : e->ra[0]; *b5 = ch ? e->rb[1] : e->ra[1]; }
static void h_ev(void *c, unsigned ev) { lg(c, (ev == AUTO_EV_STARTED || ev == AUTO_EV_DONE) ? "P%x" : "P%x", (ev == AUTO_EV_STARTED || ev == AUTO_EV_DONE) ? 0x80005bb0u : 0x80005bbcu, 0); }
static void hooks(struct auto_hooks *h, struct env *e) { memset(h, 0, sizeof *h); h->sel_ch = h_sel; h->ext_read = h_ext; h->counter_read = h_ctr; h->set_trigger = h_trg; h->timer_set = h_ts; h->timer_expired = h_te; h->refresh = h_rf; h->rec_bytes = h_rec; h->event = h_ev; h->ctx = e; }
static int hexb(const char *p, uint8_t *o, unsigned n) { for (unsigned i = 0; i < n; i++) { unsigned v; if (sscanf(p + 2 * i, "%2x", &v) != 1) return -1; o[i] = (uint8_t)v; } return 0; }
static void unpack(struct auto_sb *sb, const uint8_t *a)
{
    memset(sb, 0, sizeof *sb); memcpy(sb->mon, a, 4); sb->tb.state = a[4]; sb->disp = a[5]; sb->vsub = a[6]; sb->flag[0] = a[7]; sb->flag[1] = a[8]; sb->tb.saved40 = a[9]; sb->tb.saved43 = a[0xA];
    sb->step[0] = a[0xB]; sb->step[1] = a[0xC]; sb->prev[0] = a[0xD]; sb->prev[1] = a[0xE]; sb->iter = a[0xF]; sb->mon_sub = a[0x10]; sb->mid[0] = (uint16_t)(a[0x12] | a[0x13] << 8); sb->mid[1] = (uint16_t)(a[0x14] | a[0x15] << 8);
}
static void pack(uint8_t *a, const struct auto_sb *sb)
{
    memcpy(a, sb->mon, 4); a[4] = sb->tb.state; a[5] = sb->disp; a[6] = sb->vsub; a[7] = sb->flag[0]; a[8] = sb->flag[1]; a[9] = sb->tb.saved40; a[0xA] = sb->tb.saved43;
    a[0xB] = sb->step[0]; a[0xC] = sb->step[1]; a[0xD] = sb->prev[0]; a[0xE] = sb->prev[1]; a[0xF] = sb->iter; a[0x10] = sb->mon_sub; a[0x12] = (uint8_t)sb->mid[0]; a[0x13] = (uint8_t)(sb->mid[0] >> 8); a[0x14] = (uint8_t)sb->mid[1]; a[0x15] = (uint8_t)(sb->mid[1] >> 8);
}
int main(int argc, char **argv)
{
    static char line[16384]; FILE *f = fopen(argc > 1 ? argv[1] : "tests/vectors/r22_auto.txt", "r"); unsigned n = 0, bad = 0, checks = 0, prefix = 0;
    if (!f) { puts("no vectors"); return 1; }
    while (fgets(line, sizeof line, f)) {
        char mode; unsigned key, mask, ctr, itb; char sh[1024], ah[128], ex[64], rah[16], rbh[16], b[6][16]; char so[1024], ao[128], lgs[4096];
        uint8_t s[0x160], a[0x20], so_b[0x160], ao_b[0x20], s2[0x160], a2[0x20]; struct env e; struct auto_hooks h; struct auto_sb sb; struct zoom_state z; int r;
        if (sscanf(line, "AUTO %c %x %1023s %127s %x %x %63s %15s %15s %15s %15s %15s %15s %15s %15s %x | %1023s %127s %4095s", &mode, &key, sh, ah, &mask, &ctr, ex, rah, rbh, b[0], b[1], b[2], b[3], b[4], b[5], &itb, so, ao, lgs) != 19) { printf("parse error line %u\n", n); return 1; }
        hexb(sh, s, 0x160); hexb(ah, a, 0x20); hexb(ex, e.ext, 4); hexb(rah, e.ra, 2); hexb(rbh, e.rb, 2); hexb(so, so_b, 0x160); hexb(ao, ao_b, 0x20);
        memset(&e, 0, sizeof e); hexb(ex, e.ext, 4); hexb(rah, e.ra, 2); hexb(rbh, e.rb, 2); e.mask = mask; e.ctr = ctr;
        memset(&z, 0, sizeof z); z.saved_pos_a = (uint32_t)strtoul(b[4], 0, 16); z.saved_pos_b = (uint32_t)strtoul(b[5], 0, 16);
        unpack(&sb, a); sb.init_tb = (uint8_t)itb; hooks(&h, &e); memcpy(s2, s, sizeof s2);
        r = auto_monitor_step(s2, &sb, &h); if (!r) r = auto_key(s2, &sb, key, &z, &h);
        pack(a2, &sb); { /* AST bytes not owned by the native record keep their stock value */ uint8_t keep[0x20]; memcpy(keep, a, 0x20); for (unsigned i = 0; i < 0x20; i++) if (i <= 0x10 || i == 0x12 || i == 0x13 || i == 0x14 || i == 0x15) keep[i] = a2[i]; memcpy(a2, keep, 0x20); }
        n++;
        if (r) { printf("case %u: hook rc %d\n", n, r); bad++; continue; }
        if (mode == 'E') {
            checks += 3;
            if (memcmp(s2, so_b, sizeof s2)) { { printf("case %u: settings differ key %x disp %u:", n, key, a[5]); for (unsigned i = 0, k = 0; i < sizeof s2 && k < 6; i++) if (s2[i] != so_b[i]) { printf(" [%x] %02x/%02x", i, s2[i], so_b[i]); k++; } printf("\n"); } bad++; }
            else if (memcmp(a2, ao_b, 0x20)) { printf("case %u: AST differ\n", n); bad++; }
            else if (strcmp(e.log, strcmp(lgs, "-") ? lgs : "")) { printf("case %u: log differ\n  nat %s\n  stk %s\n", n, e.log, lgs); bad++; }
        } else {                                                     /* stock continues one more stage step after cancel/timeout; native stops: compare the common prefix and s[1] */
            size_t l = strlen(e.log); checks += 2; prefix++;
            if (s2[1] != so_b[1] && so_b[1] != 4) { printf("case %u: s[1] %u vs %u\n", n, s2[1], so_b[1]); bad++; }
            else if (strncmp(e.log, lgs, l) || (lgs[l] && lgs[l] != ';')) { printf("case %u: prefix log differ\n  nat %s\n  stk %s\n", n, e.log, lgs); bad++; }
        }
    }
    /* failure paths: a failing hook must be reported and leave the stage state un-advanced */
    {
        struct env e; struct auto_hooks h; struct auto_sb sb; uint8_t s[0x160]; struct zoom_state z; int r;
        memset(&e, 0, sizeof e); memset(&sb, 0, sizeof sb); memset(s, 0, sizeof s); memset(&z, 0, sizeof z); hooks(&h, &e); s[1] = 4; s[0x4A] = 8; sb.vsub = 1; e.mask = 1; e.fail_at = 1; e.ext[0] = 0xF0; e.ext[1] = 0x10;
        r = auto_key(s, &sb, 0, &z, &h); checks++; if (r >= 0 || sb.iter || sb.vsub != 1) { puts("fail path: sel_ch failure not reported"); bad++; }
        e.fail_at = 2; e.calls = 0; e.log[0] = 0; r = auto_key(s, &sb, 0, &z, &h); checks++; if (r >= 0 || sb.iter || sb.vsub != 1) { puts("fail path: ext_read failure not reported"); bad++; }
        s[0x4A] = 0; e.fail_at = 0; r = auto_key(s, &sb, 0, &z, &h); checks++; if (r >= 0 || sb.iter) { puts("fail path: out-of-table range index accepted"); bad++; }
        memset(s, 0, sizeof s); s[1] = 1; s[0x145] = 1; r = auto_key(s, &sb, 0xA, 0, &h); checks++; if (r >= 0 || s[1] != 1) { puts("fail path: zoom active without state accepted"); bad++; }
    }
    printf("R22 auto: %u cases (%u prefix-compared), %u checks, %u failures\n", n, prefix, checks, bad);
    return bad ? 1 : 0;
}
