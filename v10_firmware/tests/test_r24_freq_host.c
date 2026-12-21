#include <stdio.h>
#include <stdlib.h>
#include "freq_cnt.h"
static int checks, fails;
#define CHK(c, ...) do { checks++; if (!(c)) { fails++; if (fails < 20) { printf("FAIL %d: ", checks); printf(__VA_ARGS__); printf("\n"); } } } while (0)
int main(int argc, char **argv)
{
    char b[256]; FILE *f; int cases = 0;
    if (argc < 2 || !(f = fopen(argv[1], "r"))) return 2;
    while (fgets(b, sizeof b, f)) {
        unsigned long long r0f, cnt, tc, ret, out; uint64_t o = 0xEEEEEEEEEEEEEEEEull; int r;
        if (sscanf(b, "Q %llu %llu %llu %llu %llu", &r0f, &cnt, &tc, &ret, &out) != 5) continue;
        cases++;
        if (r0f & 8u) { CHK(ret == FQ_BUSY, "busy %llu", ret); continue; }                          /* bit 3 of reg 0x0F: not ready, no conversion */
        r = fq_convert((uint32_t)cnt, (uint32_t)tc, &o);
        CHK((unsigned long long)r == ret, "ret %d/%llu cnt=%llu tc=%llu", r, ret, cnt, tc);
        if (r == FQ_VALID) CHK(o == out, "out %llu/%llu cnt=%llu tc=%llu", (unsigned long long)o, out, cnt, tc);
    }
    printf("R24 freq counter: %d cases, %d checks, %d failures\n", cases, checks, fails);
    return fails != 0;
}
