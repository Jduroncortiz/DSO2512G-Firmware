#include "acq_timebase.h"
#include "acq_ctrl.h"
#define B(n) (1u << (n))
int acq_timebase_word(uint32_t W, uint32_t D, uint8_t chb, uint32_t *word)
{
    uint32_t w = 0;
    if (!word) return FPGA_ERR_RANGE;
    if (D == 0) return ACQ_TB_ERR_DIV0;
    if (chb == 0) {
        uint32_t r = W / D, q = (W * 10u) / D;                       /* 32-bit multiply wraps like the stock mul */
        if (r == 1) w = 0;
        else if (q == 25) w = B(24) | B(22) | 99u | B(27);
        else if (r == 2)  w = B(23) | B(22) | 99u | B(27);
        else if (r == 5)  w = B(27) | B(25) | B(22) | 99u;
        else if (r == 25) w = B(27) | B(26) | B(22) | 99u;
        else if (r & 1)   w = B(27) | B(22) | r;
        else if (r - 0x61A8u < 2u) w = B(22) | (0x13FFFFu + (r >> 2));
        else if (r <= 0x2711u)     w = B(22) | ((r >> 1) - 1u);
        else                       w = B(22) | (r / 2000u + 0x180000u);
    } else if (chb == 1) {
        uint32_t r = (W >> 1) / D, q = ((W * 10u) >> 1) / D;
        if (r == 1) w = 0;
        else if (q == 25) w = B(27) | B(25) | B(22) | 5u;
        else if (r <= 0x1388u) w = B(22) | (r - 1u);
        else                   w = B(22) | (r / 1000u + 0x180000u);
    }
    *word = w;
    return FPGA_OK;
}
int acq_timebase_apply(const struct fpga_ops *o, uint32_t W, uint32_t D, uint8_t chb)
{
    uint32_t w; int e = acq_timebase_word(W, D, chb, &w);
    if (e) return e;
    return (o && o->reg_write ? o->reg_write(ACQ_REG_TBASE, w) : FPGA_ERR_RANGE);
}
