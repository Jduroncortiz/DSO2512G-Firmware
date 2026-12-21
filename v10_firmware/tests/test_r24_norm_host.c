/* R24: native normal-sample plan (norm_src.c) against the vectors recorded from stock 0x8001C42C (Unicorn, tests/emu_diff_r24_norm.py). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "norm_src.h"
static int checks, fails;
#define CHK(c, ...) do { checks++; if (!(c)) { fails++; if (fails < 20) { printf("FAIL %d: ", checks); printf(__VA_ARGS__); printf("\n"); } } } while (0)
int main(int argc, char **argv)
{
    char buf[1024]; FILE *f; int cases = 0, refused = 0;
    if (argc < 2 || !(f = fopen(argv[1], "r"))) return 2;
    while (fgets(buf, sizeof buf, f)) {
        long long s38; long head, size, s2, fb, adj0; char *p = buf + 2, *e; struct ns_cfg c; struct ns_plan pl; int r;
        s38 = strtoll(p, &p, 10); head = strtol(p, &p, 10); size = strtol(p, &p, 10); s2 = strtol(p, &p, 10); fb = strtoll(p, &p, 10); adj0 = strtol(p, &p, 10);
        memset(&c, 0, sizeof c); c.s38 = s38; c.head = (int32_t)head; c.size = (int32_t)size; c.chmode = (uint8_t)s2; c.fm_bits = (uint32_t)fb;
        r = ns_plan_make(&c, &pl); cases++;
        if (r) { refused++; CHK(r != 0, "x"); continue; }
        { unsigned long d, st, cn, ch, pa; int k = 0; e = p; while (*e == ' ') e++;
          while (*e && *e != '\n') {
              d = strtoul(e, &e, 10); e++; st = strtoul(e, &e, 10); e++; cn = strtoul(e, &e, 10); e++; ch = strtoul(e, &e, 10); e++; pa = strtoul(e, &e, 10); if (*e == ';') e++;
              CHK(st == (unsigned long)pl.start && cn == pl.count && pa == pl.param && ch == (unsigned long)k && d == (k ? 0x801EF6D8ul : 0x801EDB80ul), "call %d s2=%ld start %lu/%d count %lu/%u param %lu/%u", k, s2, st, pl.start, cn, pl.count, pa, pl.param);
              k++; }
          CHK(k == (s2 == 1 ? 2 : 1), "ncalls %d s2=%ld", k, s2);
          CHK((unsigned long)adj0 == pl.adj0, "adj0 %ld/%u", adj0, pl.adj0); }
    }
    fclose(f);
    printf("R24 normal-sample plan: %d cases (%d refused), %d checks, %d failures\n", cases, refused, checks, fails);
    return fails != 0;
}
