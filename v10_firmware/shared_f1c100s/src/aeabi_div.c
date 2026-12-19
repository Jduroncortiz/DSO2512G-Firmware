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
