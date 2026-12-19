#include "fpga_if.h"
/* Reconstruction of stock 0x8000F7DC (V2.0.5-III). Line references are to the stock routine.
 *   r5 = count/1000 ; r8 = count - 1000*r5 ; r4 = start (<<1 if chB enabled)
 *   reg 0x16 <- param-1 ; reg 0x03 <- r4 ; reg 0x02 <- (shadow & ~8 | single<<3 | 0x20)
 *   delay_us((r4&0x3FF)*41>>11 + 20*param) ; burst select 0x8A (=reg 0x0A|0x80, 0x800153C0)
 *   loop r5 times: read 1000 B ; delay_us(20*param)   ; if r8: read r8 B ; CS release (0x800153B4)
 *   shadow &= ~0x20 ; reg 0x02 <- shadow */
int fpga_sample_read(const struct fpga_ops *o, uint8_t *sh, const struct fpga_sample_req *q)
{
    if (!o || !sh || !q || !q->dst || q->param == 0 || q->param > 0xFFFFFFu) return FPGA_ERR_RANGE;
    uint32_t blocks = q->count / 1000u, rem = q->count - blocks * 1000u;
    uint32_t addr = q->chb_enable ? q->start << 1 : q->start;
    uint32_t x = addr & 0x3FFu, wait = ((x * 41u) >> 11) + 20u * q->param;
    uint8_t s = (uint8_t)((*sh & ~8u) | ((q->single ? 1u : 0u) << 3) | 0x20u);
    int r;
    if ((r = o->reg_write(0x16, q->param - 1u)) || (r = o->reg_write(0x03, addr))) return r;
    *sh = s;
    if ((r = o->reg_write(0x02, s))) return r;
    if ((r = o->delay_us(wait))) return r;
    if ((r = o->burst_begin(0x0A))) return r;
    for (uint32_t i = 0; i < blocks && !r; i++) {
        r = o->burst_read(q->dst + (size_t)i * 1000u, 1000u);
        if (!r) r = o->delay_us(20u * q->param);
    }
    if (!r && rem) r = o->burst_read(q->dst + (size_t)blocks * 1000u, rem);
    int e = o->burst_end();                       /* always release chip select */
    *sh = (uint8_t)(*sh & ~0x20u);
    int w = o->reg_write(0x02, *sh);
    return r ? r : (e ? e : w);
}
