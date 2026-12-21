#include "freq_cnt.h"
int fq_convert(uint32_t counter, uint32_t timecnt, uint64_t *out)
{
    uint64_t x, k, d, m;
    if (counter == 0 || timecnt == 0) return FQ_INVALID;                                  /* 0x8000F43C..0x8000F444 */
    x = (uint64_t)timecnt * 0xC3500ull / counter;                                         /* umull by 0xC3500, signed 64-bit divide 0x800005D0 (operands < 2^52) */
    if (x == 0) return FQ_INVALID;                                                        /* 0x8000F47C */
    if (x < 100000000ull)        { k = 1000000000000000000ull; d = 1;     m = 100; }       /* 0x8000F49C: (1e18 / X) * 100 */
    else if (x < 1000000000ull)  { k = 1000000000000000000ull; d = 10;    m = 10; }        /* 0x8000F4E8: (1e18 / (X/10)) * 10 */
    else if (x < 10000000000ull) { k = 1000000000000000000ull; d = 100;   m = 1; }         /* 0x8000F540: 1e18 / (X/100) */
    else if (x < 100000000000ull){ k = 100000000000000000ull;  d = 1000;  m = 1; }         /* 0x8000F580: 1e17 / (X/1000) */
    else                         { k = 10000000000000000ull;   d = 10000; m = 1; }         /* 0x8000F5B0: 1e16 / (X/10000) */
    *out = (k / (x / d)) * m;
    return FQ_VALID;
}
