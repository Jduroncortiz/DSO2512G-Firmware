#include "norm_src.h"
/* count n (0x8001C42C): x = f2u((fm * 300.0f) * 100.0f); n = (u16)(x/100 + (x%100 != 0)). Single-precision multiplies in stock order (0x8002361C); f2u = truncation 0x8002348C. */
static int count_from_float(uint32_t bits, uint32_t *n)
{
    union { uint32_t u; float f; } a; volatile float t; uint32_t x;
    a.u = bits; t = a.f * 300.0f; t = t * 100.0f;
    if (!(t >= 0.0f) || t >= 4294967296.0f) return NS_ERR_FLOAT;                  /* negative, NaN, >= 2^32: stock error path not decoded (U) -> refuse */
    x = (uint32_t)t;
    *n = (uint32_t)(uint16_t)(x / 100u + ((x % 100u) != 0u));
    return NS_OK;
}
int ns_plan_make(const struct ns_cfg *c, struct ns_plan *p)
{
    int64_t q, rem; int32_t pos; uint32_t n, r6, r1, hi; int r;
    if (!c || !p || c->size <= 0) return NS_ERR_ARG;
    if ((r = count_from_float(c->fm_bits, &n))) return r;
    if (n == 0) return NS_ERR_ARG;
    q = c->s38 / 1000; rem = c->s38 % 1000;
    if (c->s38 > 0) { pos = (int32_t)(q + (rem > 0 ? 1 : 0)); p->adj0 = rem ? (uint32_t)(1000 - (int32_t)rem) : 0u; }       /* 0x80010768..0x8001078C */
    else { pos = (int32_t)q; p->adj0 = (uint32_t)((-c->s38) % 1000); }                                                       /* 0x80010794..0x800107CC */
    pos = c->head - pos;
    if (pos < 0) pos += c->size; else if (c->size <= pos) pos -= c->size;                                                     /* 0x800107D0..0x800107F0 */
    if (pos < 0) return NS_ERR_RANGE;
    r1 = n * 0xAEC3u + 0xAEC3u; hi = (uint32_t)(((uint64_t)n * 0x57619F1u) >> 32);                                            /* 0x80010850..0x80010868 */
    if (c->chmode == 0) {
        if (n <= 0x1770u) r6 = 1u;
        else { uint32_t t = n + (((uint32_t)-375 * (hi >> 7)) << 4); r6 = (r1 >> 28) + ((int32_t)t > 0 ? 1u : 0u); }
    } else if (c->chmode == 1) {
        if (n <= 0xBB8u) r6 = 1u;
        else { uint32_t t = n + (((uint32_t)-375 * (hi >> 6)) << 3); r6 = (r1 >> 27) + ((int32_t)t > 0 ? 1u : 0u); }
    } else r6 = 1u;
    if (r6 == 0) return NS_ERR_ARG;
    p->start = pos; p->n = n; p->param = r6; p->count = n / r6;
    return NS_OK;
}
