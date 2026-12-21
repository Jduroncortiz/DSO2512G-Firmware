#include "power.h"
int power_bar_from_raw(uint8_t raw, uint8_t *bar)
{
    uint32_t v = (uint32_t)(((uint64_t)((uint32_t)(raw & 0x3Fu) * 0xEA60u) * 0xd62b80d7ull) >> 32) >> 9;   /* stock 0x8001A044 */
    v = (uint32_t)(((uint64_t)(v + 0x87u) * 0x51eb851full) >> 32) >> 5;
    if (v <= 0x20u) return 1;
    if (v == 0x21u) { *bar = 2; return 0; }
    if (v <= 0x23u) { *bar = 4; return 0; }
    { uint32_t b = (uint32_t)(((uint64_t)((v - 0x23u) * 24u) * 0xcccccccdull) >> 32) >> 3; b += 4u; *bar = (uint8_t)(b > POWER_BAR_FULL ? POWER_BAR_FULL : b); }
    return 0;
}
void power_init(struct power_state *p, uint8_t en) { uint8_t *b = (uint8_t *)p; for (unsigned i = 0; i < sizeof *p; i++) b[i] = 0; p->autooff_en = en != 0; }
void power_tick(struct power_state *p, uint8_t raw)
{
    uint8_t bar = p->bar;
    if (p->idle_s < POWER_AUTOOFF_S) p->idle_s++;
    p->autooff_due = (uint8_t)(p->autooff_en && p->idle_s >= POWER_AUTOOFF_S);
    if (p->warm < POWER_WARMUP) { p->warm++; p->valid = 0; p->shutdown_req = p->autooff_due; return; }    /* uninitialised / settling ADC value: no reading, no battery decision */
    p->raw = raw & 0x3Fu; p->valid = 1; p->low = (uint8_t)power_bar_from_raw(raw, &bar); if (!p->low) p->bar = bar;
    p->lowcnt = p->low ? (uint8_t)(p->lowcnt < 255 ? p->lowcnt + 1 : 255) : 0; p->low_conf = p->lowcnt >= POWER_LOW_CONFIRM;
    p->shutdown_req = (uint8_t)(p->low_conf || p->autooff_due);
}
void power_activity(struct power_state *p) { p->idle_s = 0; p->autooff_due = 0; if (!p->low_conf) p->shutdown_req = 0; }
