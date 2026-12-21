/* R21: native roll fetch plan (acq_roll_fetch_plan) against Unicorn runs of the stock worker 0x8001747C (tests/vectors/r21_roll.txt from tests/emu_diff_r21_roll.py).
 * The vectors observe the ORIGINAL stock routine with stubbed FPGA read / engines; they are not acquisition data. Host only. NOT hardware validated. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "acq_session.h"
static int fails, checks, n;
#define CK(c) do { checks++; if (!(c)) { fails++; if (fails < 10) printf("FAIL %d (vec %d): %s\n", __LINE__, n, #c); } } while (0)
int main(int argc, char **argv)
{
    FILE *f = fopen(argc > 1 ? argv[1] : "tests/vectors/r21_roll.txt", "r"); static char ln[1024]; int nrej = 0, nok = 0, nb_only = 0;
    CK(f != 0);
    while (f && fgets(ln, sizeof ln, f)) {
        unsigned md, s2, s78, size, tail, head, ee, e0, e2, fmb; unsigned long long d0; char *bar = strchr(ln, '|'), *p; unsigned long dst, st, cnt, ch, par; unsigned sb10, sb14, sb18, sb1c; int nf = 0;
        struct acq_cfg c; struct acq_plan pl; int32_t start; int rc;
        n++; if (!bar || strncmp(ln, "ROLLF ", 6)) continue;
        sscanf(ln + 6, "%x %x %x %x %x %x %x %x %x %x %llx", &md, &s2, &s78, &size, &tail, &head, &ee, &e0, &e2, &fmb, &d0);
        p = bar + 1; { unsigned long st0 = 0, cnt0 = 0, par0 = 0; unsigned long long dummy;
          while ((p = strstr(p, "F:"))) { sscanf(p, "F:%lx:%lu:%lu:%lu:%lu", &dst, &st, &cnt, &ch, &par); if (!nf) { st0 = st; cnt0 = cnt; par0 = par; } nf++; CK(ch == (unsigned long)nf - 1 && st == st0 && cnt == cnt0 && par == par0); p += 2; }
          (void)dummy; st = st0; cnt = cnt0; par = par0; }
        bar = strchr(bar + 1, '|'); sscanf(bar + 1, "%x %x %x %x", &sb10, &sb14, &sb18, &sb1c);
        memset(&c, 0, sizeof c); c.mode = (uint8_t)md; c.chb_enable = (uint8_t)s2; c.ring_size = (int32_t)size; c.ring_tail = (int32_t)tail; c.ring_head = (int32_t)head; c.mult_bits = fmb;
        c.win_first = (uint16_t)e0; c.win_last = (uint16_t)e2; c.flag_ed = 1; c.flag_ee = (uint8_t)ee;
        rc = acq_roll_fetch_plan(&c, (int64_t)d0, &start, &pl);
        if (st >= size) { CK(rc != 0); nrej++; continue; }                      /* stock would hand an out-of-ring index to the FPGA: native refuses (DEV) */
        CK(rc == 0); if (rc) continue;
        CK((unsigned long)start == st && pl.count == cnt && pl.param == par && sb10 == pl.count && sb14 == pl.per_unit);
        CK((uint32_t)(uint64_t)pl.scaled == sb18 && (uint32_t)((uint64_t)pl.scaled >> 32) == sb1c);
        CK(nf == ((s2 == 1 && s78 != 0) ? 2 : 1));                               /* stock fetches CH-B only with s[0x78] != 0; native follows the normal-capture rule (s[2]==1): documented DEV */
        if (s2 == 1 && s78 == 0) nb_only++;
        nok++;
    }
    if (f) fclose(f);
    printf("R21 roll plan: %d plans matched stock (%d refused as out-of-ring, %d with the CH-B/s[0x78] deviation), %d checks, %d failures\n", nok, nrej, nb_only, checks, fails);
    return fails != 0;
}
