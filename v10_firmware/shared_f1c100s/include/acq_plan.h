/* Acquisition read-plan arithmetic for stock V2.0.5-III worker 0x8001747C (main path, settings[0xEF] != 1).
 * Evidence: RECONSTRUCTED FROM DISASSEMBLY (R) and HOST-TESTED (H) only. Pure integer arithmetic, no peripheral access, nothing hardware-validated.
 * Stock float step: x = f2u( i2f(n) * s_float[0xE4] ). i2f 0x800234E0 and the multiply 0x8002361C stay in the stock firmware; this module takes the
 * float's IEEE bits or the resulting x. f2u (0x8002348C) is reconstructed for the range that was read; other ranges are reported as unestablished.
 * Defensive deviations from stock are marked DEV below; everything else is bit-exact stock behaviour including 32-bit wrap. */
#ifndef ACQ_PLAN_H
#define ACQ_PLAN_H
#include <stdint.h>
#define ACQ_MAX_READ_POINTS 3000u   /* x/3000: no read asks for more than 3000 points (R, from 0x80017614/0x80017624) */
struct acq_plan {
    uint32_t param;      /* r7 = ceil(x/3000), passed to 0x8000F7DC (FPGA reg 0x16 <- param-1); meaning unknown (U) */
    uint32_t count;      /* r8 = x/param, 1..3000 */
    uint32_t per_unit;   /* [0x8009E350+0x14] = count*25000/n (count*25000 <= 75,000,000: no 32-bit overflow possible) */
    int64_t  scaled;     /* [0x8009E350+0x18]: s[0xD0] if count<=1024 else ((s[0xD0]/param)<<10)/count, SIGNED 64-bit (stock uses the signed divide 0x800005D0) */
    int      scaled_wrapped;  /* 1 if (s[0xD0]/param)<<10 does not fit in 63 bits: the stock result is then the 64-bit wrapped value (kept; DEV: flag only) */
};
/* Stock ring-index step (0x800175B4-0x800175F0, 0x8001788C): 32-bit wrapping subtract, signed compares, at most ONE correction by `size`.
 * head=s[0x44], tail=s[0x30], size=s[0x10]. Bit-exact stock result, including when it falls outside [0,size) (e.g. size<=0, |head-tail|>size). */
int32_t acq_ring_start(int32_t head, int32_t tail, int32_t size, int clamp);
/* DEV: same, but refuses (returns -1) when size<=0 or the single-wrap result is outside [0,size). Stock would pass such an index to the FPGA address register. */
int32_t acq_ring_start_checked(int32_t head, int32_t tail, int32_t size, int clamp);
/* f2u 0x8002348C, established for finite non-negative floats below 2^32 (truncation toward zero). Negative, NaN/Inf and >=2^32 inputs take the stock
 * error path that was not decoded: this returns 0 and sets *ok=0 (U). */
uint32_t acq_f32_to_u32(uint32_t bits, int *ok);
/* n = s[0xE2]-s[0xE0]+1 (1..65536). DEV: returns -1 (stock divides by zero) when n==0 or x==0 or out==NULL. */
int acq_plan_make(uint32_t n, uint32_t x, int64_t d0, struct acq_plan *out);
#endif
