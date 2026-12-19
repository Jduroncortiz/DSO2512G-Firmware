#include "acq_plan.h"
int32_t acq_ring_start(int32_t head, int32_t tail, int32_t size, int clamp)
{
    int32_t r = (int32_t)((uint32_t)head - (uint32_t)tail);          /* ARM `sub`: wraps, no signed-overflow UB */
    if (clamp) return r < 0 ? 0 : r;                                  /* 0x8001788C */
    if (r < 0) return (int32_t)((uint32_t)r + (uint32_t)size);        /* 0x800175E0 addlt */
    if (size <= r) r = (int32_t)((uint32_t)r - (uint32_t)size);       /* 0x800175E8 suble (single correction) */
    return r;
}
int32_t acq_ring_start_checked(int32_t head, int32_t tail, int32_t size, int clamp)
{
    int32_t r;
    if (size <= 0) return -1;
    r = acq_ring_start(head, tail, size, clamp);
    return (r < 0 || r >= size) ? -1 : r;
}
uint32_t acq_f32_to_u32(uint32_t b, int *ok)
{
    uint32_t e = b >> 23;                       /* 9 bits: sign in bit 8, as `lsrs r1,r0,#23` */
    int32_t sh = 158 - (int32_t)e;
    if (ok) *ok = 1;
    if (sh >= 0) { uint32_t v = (b << 8) | 0x80000000u; return sh >= 32 ? 0u : (v >> sh); }
    if (ok) *ok = 0;
    return 0u;
}
int acq_plan_make(uint32_t n, uint32_t x, int64_t d0, struct acq_plan *o)
{
    uint32_t q, rem; int64_t t;
    if (!o || n == 0 || x == 0) return -1;
    q = x / ACQ_MAX_READ_POINTS; rem = x - q * ACQ_MAX_READ_POINTS;   /* 0x80017608..0x80017624: umull by 0x057619F1, >>38 == /3000 */
    o->param = q + (rem != 0);
    o->count = x / o->param;
    o->per_unit = o->count * 25000u / n;
    o->scaled_wrapped = 0;
    if (o->count <= 1024u) { o->scaled = d0; return 0; }
    t = d0 / (int64_t)o->param;                                       /* signed 64-bit divide 0x800005D0 (truncates toward zero) */
    o->scaled_wrapped = (t > (INT64_MAX >> 10) || t < (INT64_MIN >> 10));
    t = (int64_t)((uint64_t)t << 10);                                 /* lsl/orr pair at 0x80017670..0x80017678: 64-bit shift, wraps */
    o->scaled = t / (int64_t)o->count;
    return 0;
}
