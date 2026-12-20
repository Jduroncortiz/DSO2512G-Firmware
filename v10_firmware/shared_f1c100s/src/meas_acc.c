#include "meas_acc.h"
int32_t meas_scale_from_s90(int32_t v) { return v / 25; }       /* smull 0x51EB851F, asr 35, minus sign bit = signed division by 25 truncating toward zero (0x80006B3C, constant at 0x800070CC) */
void meas_accumulate(const uint8_t *d, uint32_t n, int32_t scale, int64_t off, struct meas_acc *o)
{
    o->sum = 0; o->vmax = -128; o->vmin = 128; o->sumsq = 0;
    for (uint32_t i = 0; i < n; i++) {
        int32_t v = (int32_t)d[i] - 128;
        int32_t t = (int32_t)((uint32_t)scale * (uint32_t)v);          /* 32-bit mul */
        uint64_t dd = (uint64_t)((int64_t)t - off);
        o->sum = (int32_t)((uint32_t)o->sum + (uint32_t)v);
        o->sumsq += dd * dd;
        if (v > o->vmax) o->vmax = v;
        if (v < o->vmin) o->vmin = v;
    }
}
