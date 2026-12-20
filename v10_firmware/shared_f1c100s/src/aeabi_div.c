/* ARM926EJ-S has no hardware divider. Minimal EABI run-time helpers (own implementation, shift-subtract) so that no libgcc/compiler-rt is linked
 * and GCC and Clang builds behave identically. Division by zero returns 0 / remainder = dividend (no trap: this firmware has no handler). */
#include <stdint.h>
typedef struct { uint32_t q, r; } udivmod_t;
static udivmod_t udm(uint32_t n, uint32_t d)
{
    udivmod_t o = { 0, 0 };
    if (!d) { o.r = n; return o; }
    uint32_t q = 0, r = 0;
    for (int i = 31; i >= 0; i--) {
        r = (r << 1) | ((n >> i) & 1u);
        if (r >= d) { r -= d; q |= 1u << i; }
    }
    o.q = q; o.r = r; return o;
}
uint32_t __aeabi_uidiv(uint32_t n, uint32_t d) { return udm(n, d).q; }
uint64_t __aeabi_uidivmod(uint32_t n, uint32_t d) { udivmod_t o = udm(n, d); return (uint64_t)o.q | ((uint64_t)o.r << 32); }
int32_t __aeabi_idiv(int32_t n, int32_t d)
{
    uint32_t un = n < 0 ? 0u - (uint32_t)n : (uint32_t)n, ud = d < 0 ? 0u - (uint32_t)d : (uint32_t)d;
    uint32_t q = udm(un, ud).q;
    return ((n < 0) != (d < 0)) ? (int32_t)(0u - q) : (int32_t)q;
}
uint64_t __aeabi_idivmod(int32_t n, int32_t d)
{
    int32_t q = __aeabi_idiv(n, d);
    int32_t r = n - q * d;
    return (uint64_t)(uint32_t)q | ((uint64_t)(uint32_t)r << 32);
}

/* 64-bit helpers (R9; needed by acq_plan_make, which mirrors stock udivmod64 0x800005D0). Portable core + ARM EABI veneers.
 * Division by zero: quotient 0, remainder = dividend (same policy as the 32-bit helpers). Signed: quotient truncates toward zero, remainder takes the dividend's sign. */
void f1c_udivmod64(uint64_t n, uint64_t d, uint64_t *q, uint64_t *r)
{
    uint64_t qq = 0, rr = 0;
    if (!d) { *q = 0; *r = n; return; }
    for (int i = 63; i >= 0; i--) {
        rr = (rr << 1) | ((n >> i) & 1u);
        if (rr >= d) { rr -= d; qq |= 1ull << i; }
    }
    *q = qq; *r = rr;
}
void f1c_sdivmod64(int64_t n, int64_t d, int64_t *q, int64_t *r)
{
    uint64_t un = n < 0 ? 0ull - (uint64_t)n : (uint64_t)n, ud = d < 0 ? 0ull - (uint64_t)d : (uint64_t)d, uq, ur;
    f1c_udivmod64(un, ud, &uq, &ur);
    *q = ((n < 0) != (d < 0)) ? (int64_t)(0ull - uq) : (int64_t)uq;
    *r = n < 0 ? (int64_t)(0ull - ur) : (int64_t)ur;
}
#ifdef __arm__
/* AEABI: in r0:r1 = numerator, r2:r3 = denominator; out r0:r1 = quotient, r2:r3 = remainder. */
__asm__(".text\n.arm\n"
        ".global __aeabi_uldivmod\n.type __aeabi_uldivmod,%function\n__aeabi_uldivmod:\n"
        " push {r4, lr}\n sub sp, sp, #24\n add r4, sp, #8\n str r4, [sp]\n add r4, sp, #16\n str r4, [sp, #4]\n bl f1c_udivmod64\n"
        " ldr r0, [sp, #8]\n ldr r1, [sp, #12]\n ldr r2, [sp, #16]\n ldr r3, [sp, #20]\n add sp, sp, #24\n pop {r4, pc}\n"
        ".global __aeabi_ldivmod\n.type __aeabi_ldivmod,%function\n__aeabi_ldivmod:\n"
        " push {r4, lr}\n sub sp, sp, #24\n add r4, sp, #8\n str r4, [sp]\n add r4, sp, #16\n str r4, [sp, #4]\n bl f1c_sdivmod64\n"
        " ldr r0, [sp, #8]\n ldr r1, [sp, #12]\n ldr r2, [sp, #16]\n ldr r3, [sp, #20]\n add sp, sp, #24\n pop {r4, pc}\n");
#endif
