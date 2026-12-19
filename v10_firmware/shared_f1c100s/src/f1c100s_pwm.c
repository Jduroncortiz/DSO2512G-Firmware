#include "f1c100s_pwm.h"
#include "f1c100s_pio.h"
#define PWM_CLK 24000000u
uint32_t f1c_pwm_duty_counts(uint32_t freq, uint32_t pct)
{
    if (!freq || freq > PWM_CLK) return 0;
    uint32_t period = PWM_CLK / freq;
    if (pct > 100u) return 0;                                   /* 100 * 24e6 fits in 32 bits */
    return (pct * period) / 100u;
}
static int wait_ready(uint32_t mask, uint32_t budget)         /* stock polls PCCR bit 29 (ch1) until clear before writing the period register */
{
    while (f1c_rd32(F1C_PWM_BASE) & mask) if (!budget--) return F1C_PWM_TIMEOUT;
    return F1C_PWM_OK;
}
int f1c_pwm1_init(uint32_t freq, uint32_t budget)
{
    if (!freq || freq > PWM_CLK) return F1C_PWM_RANGE;
    uint32_t c = 0x1Fu | (1u << 5) | (freq == PWM_CLK ? 1u << 9 : 0u);
    uint32_t v = f1c_rd32(F1C_PWM_BASE) & ~(0xC00000u | 0x3F8000u);
    v |= c << 15;
    f1c_wr32(F1C_PWM_BASE, v);
    f1c_wr32(F1C_PWM_BASE, v | 0x200000u);
    int r = wait_ready(0x20000000u, budget); if (r) return r;
    uint32_t p = PWM_CLK / freq - 1u;
    uint32_t d = f1c_rd32(F1C_PWM_BASE + 8u) & 0xFFFFu; if (d > p) d = p;   /* stock keeps the old duty, clamped (S 0x80001D44-0x80001D88) */
    f1c_wr32(F1C_PWM_BASE + 8u, (p << 16) | d);
    return F1C_PWM_OK;
}
int f1c_pwm1_set_percent(uint32_t freq, uint32_t pct, uint32_t budget)
{
    if (!freq || freq > PWM_CLK || pct > 100u) return F1C_PWM_RANGE;
    int r = wait_ready(0x20000000u, budget); if (r) return r;
    uint32_t period = PWM_CLK / freq, duty = f1c_pwm_duty_counts(freq, pct);
    uint32_t cur = f1c_rd32(F1C_PWM_BASE + 8u) >> 16;
    if (duty > cur) duty = cur;                                  /* stock clamps duty to the programmed period field */
    (void)period;
    f1c_wr32(F1C_PWM_BASE + 8u, (cur << 16) | duty);
    return F1C_PWM_OK;
}
