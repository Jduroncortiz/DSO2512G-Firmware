#include "f1c100s_timer.h"
#include "f1c100s_pio.h"
/* A 10 ms chunk is 30,000 ticks at the nominal 3 MHz. Poll budgets are
 * conservative finite software limits; actual latency needs target testing.
 * No dependency on an interrupt or a second potentially stalled timer. */
#define POLL_LIMIT 2000000u
#define CHUNK_TICKS 30000u
int f1c_timer1_init(void)
{
    f1c_wr32(F1C_TMR1_BASE + 4u, 0xFFFFFFFFu);
    f1c_wr32(F1C_TMR1_BASE, 0x34u);
    f1c_wr32(F1C_TMR1_BASE, 0x36u);
    for (uint32_t n = 0; n < POLL_LIMIT; ++n) {
        uint32_t ctrl = f1c_rd32(F1C_TMR1_BASE);
        if (!(ctrl & 2u)) {
            f1c_wr32(F1C_TMR1_BASE, ctrl | 1u);
            return F1C_TIMER_OK;
        }
    }
    return F1C_TIMER_TIMEOUT;
}
uint32_t f1c_timer1_cur(void) { return f1c_rd32(F1C_TMR1_BASE + 8u); }
static int wait_ticks(uint32_t ticks)
{
    while (ticks) {
        uint32_t chunk = ticks > CHUNK_TICKS ? CHUNK_TICKS : ticks;
        uint32_t start = f1c_timer1_cur(), n;
        for (n = 0; n < POLL_LIMIT; ++n)
            if ((uint32_t)(start - f1c_timer1_cur()) >= chunk) break;
        if (n == POLL_LIMIT) return F1C_TIMER_TIMEOUT;
        ticks -= chunk;
    }
    return F1C_TIMER_OK;
}
int f1c_delay_ms(uint32_t ms)
{
    if (ms > UINT32_MAX / 3000u) return F1C_TIMER_RANGE;
    return wait_ticks(ms * 3000u);
}
int f1c_delay_us(uint32_t us)
{
    if (us > UINT32_MAX / 3u) return F1C_TIMER_RANGE;
    return wait_ticks(us * 3u);
}
