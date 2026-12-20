/* R12: native timers + capture/trigger state machine vs the stock 0x8001B314 executed in the ARM model (tests/emu_diff_r12_trig.py). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "acq_trig.h"
static int fails, checks;
#define CK(c) do { checks++; if (!(c)) { fails++; if (fails < 15) printf("FAIL %s:%d %s (scen %u tick %u)\n", __FILE__, __LINE__, #c, scen, tk); } } while (0)
static unsigned scen, tk;
static uint8_t rr[64]; static uint32_t rv[64]; static unsigned nr, ir, nw; static uint8_t wr_[128]; static uint32_t wv[128]; static int rd_mismatch;
static int f_rd(uint8_t r, uint32_t *v) { if (ir >= nr || rr[ir] != r) { rd_mismatch = 1; *v = 0; return 0; } *v = rv[ir++]; return 0; }
static int f_wr(uint8_t r, uint32_t v) { if (nw < 128) { wr_[nw] = r; wv[nw] = v; nw++; } return 0; }
static unsigned hex(const char *p, uint8_t *o, unsigned n) { for (unsigned i = 0; i < n; i++) { unsigned v; sscanf(p + 2 * i, "%2x", &v); o[i] = (uint8_t)v; } return n; }
int main(int argc, char **argv)
{
    FILE *f = fopen(argc > 1 ? argv[1] : "tests/vectors/r12_trig_vectors.txt", "r"); static char line[2048]; uint8_t img[0x159]; struct acq_trig t; struct acq_settings set; struct acq_hw_shadow sh; struct fpga_ops o;
    unsigned ticks = 0, skipped = 0, evs[16] = {0}; int live = 0; unsigned rolls = 0; memset(&o, 0, sizeof o); o.reg_write = f_wr; o.reg_read = f_rd;
    if (!f) { puts("no vectors"); return 2; }
    while (fgets(line, sizeof line, f)) {
        if (!strncmp(line, "SCEN", 4)) {
            long long clk, w8, w12, w16, w20, reg2, ts, prev, n; int pos; hex(line + 5, img, 0x159); sscanf(line + 5 + 0x159 * 2, "%lld %lld %lld %lld %lld %lld %lld %lld %lld", &clk, &w8, &w12, &w16, &w20, &reg2, &ts, &prev, &n); (void)pos; (void)w12; (void)w16; (void)w20;
            acq_trig_init(&t); t.sig = (uint8_t)(ts & 1); t.toggle = (uint8_t)(ts >> 1); t.prev_pos = (uint32_t)prev; sh.reg2 = (uint8_t)reg2; sh.reg6 = 0; sh.armed = 0;
            acq_settings_view(img, &set); set.cfg.trig_wrap = (uint32_t)w8; scen++; tk = 0; live = 1;
        } else if (!strncmp(line, "TICK", 4) && live) {
            long long now; int pos, nrd, nwr; char *p; uint8_t post[0x159]; unsigned ev = 0, fl0, fl1, r2;
            sscanf(line + 5, "%lld %d%n", &now, &nrd, &pos); p = line + 5 + pos; nr = 0; ir = 0;
            if (nrd) for (int i = 0; i < nrd; i++) { long long rg, v; int q; sscanf(p, " %lld:%lld%n", &rg, &v, &q); p += q; rr[nr] = (uint8_t)rg; rv[nr] = (uint32_t)v; nr++; } else { while (*p == ' ') p++; p += 1; }
            sscanf(p, " %d%n", &nwr, &pos); p += pos; unsigned ew[128], ev_[128]; for (int i = 0; i < nwr; i++) { long long rg, v; int q; sscanf(p, " %lld:%lld%n", &rg, &v, &q); p += q; ew[i] = (unsigned)rg; ev_[i] = (unsigned)v; }
            if (!nwr) { while (*p == ' ') p++; p += 1; }
            while (*p == ' ') p++;
            hex(p, post, 0x159); p += 0x159 * 2; sscanf(p, "%u %u %u", &fl0, &fl1, &r2);
            nw = 0; rd_mismatch = 0; int r = acq_trig_tick(&t, img, &set, 250000000u, &o, &sh, (uint32_t)now, &ev); ticks++;
            if (r) { skipped++; live = 0; continue; }
            if (getenv("DBG") && fails < 3 && nw != (unsigned)nwr) { printf("scen %u tick %u native:", scen, tk); for (unsigned i = 0; i < nw; i++) printf(" %u:%u", wr_[i], wv[i]); printf("\n stock:"); for (int i = 0; i < nwr; i++) printf(" %u:%u", ew[i], ev_[i]); printf("\n"); }
            CK(!rd_mismatch && ir == nr); CK(nw == (unsigned)nwr); for (unsigned i = 0; i < nw && i < (unsigned)nwr; i++) CK(wr_[i] == ew[i] && wv[i] == ev_[i]);
            CK(!memcmp(img, post, 0x159)); CK(t.sig == fl0 && t.toggle == fl1 && sh.reg2 == r2);
            for (unsigned b = 0; b < 4; b++) if (ev & (1u << b)) evs[b]++;
            if (ev & ACQ_EV_ROLL) rolls++;
            tk++;
        }
    }
    printf("R12 trigger machine: %u scenarios, %u ticks (%u scenarios stopped on native refusal), events armed %u triggered %u forced %u stopped %u, roll steps %u; %d checks, %d failures\n", scen, ticks, skipped, evs[0], evs[1], evs[2], evs[3], rolls, checks, fails);
    return fails ? 1 : 0;
}
