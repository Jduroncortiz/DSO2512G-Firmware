#include "platform.h"
#include "f1c100s_pio.h"
volatile uint32_t plat_last_exception[2];
int plat_clock_init(void)
{
    uint32_t r, n;
    f1c_wr32(PLAT_CCU_STAB0, 0x1FFu); f1c_wr32(PLAT_CCU_STAB1, 0x1FFu);
    f1c_wr32(PLAT_CCU_CPU_SRC, 0x00020000u); f1c_wr32(PLAT_CCU_BUS_CFG, 0x00012110u);
    r = (f1c_rd32(PLAT_CCU_PLL_CPU) & 0xFFFCE0CCu) | 0x1000u | 0x80000000u;
    f1c_wr32(PLAT_CCU_PLL_CPU, r);
    for (n = 0xFFFu; n; n--) if (f1c_rd32(PLAT_CCU_PLL_CPU) & 0x10000000u) return 0;
    return -1;
}
void plat_wdog_feed(void) { f1c_wr32(PLAT_WDOG_CTRL, 0x14AFu); }
void plat_wdog_enable(void)
{
    f1c_wr32(PLAT_WDOG_CFG, f1c_rd32(PLAT_WDOG_CFG) | 1u);
    f1c_wr32(PLAT_WDOG_MODE, (f1c_rd32(PLAT_WDOG_MODE) & ~0xF0u) | (PLAT_WDOG_INTV << 4));
    f1c_wr32(PLAT_WDOG_MODE, f1c_rd32(PLAT_WDOG_MODE) | 1u);
}
void plat_lradc_init(void) { f1c_wr32(PLAT_LRADC_CTRL, (f1c_rd32(PLAT_LRADC_CTRL) & 0x00FFC082u) | 0x02000261u); }
void plat_mmu_table(uint32_t t[PLAT_TTB_ENTRIES])
{
    for (uint32_t i = 0; i < PLAT_TTB_ENTRIES; i++) t[i] = (i << 20) | 0xC12u;
    for (uint32_t i = 0x800u; i < 0x800u + (PLAT_DRAM_SIZE >> 20); i++) t[i] = (i << 20) | 0xC1Au;
}
void plat_latch_assert(void) { f1c_pio_set(F1C_PORT_E, 0x40u); f1c_pio_config(F1C_PORT_E, 0x40u, F1C_MODE_OUT, F1C_PULL_DOWN); }
void plat_latch_release(void) { f1c_pio_clear(F1C_PORT_E, 0x40u); }
void plat_vectors_image(uint32_t v[16], const uint32_t addr[8])
{
    for (unsigned i = 0; i < 8; i++) { v[i] = 0xE59FF018u; v[8 + i] = addr[i]; }   /* ldr pc, [pc, #0x18]; literal pool at +0x20. DEVIATION: stock slot 0 is a branch and slot 5 a NOP; native uses ldr pc in all 8 slots */
}
void plat_exception(uint32_t kind, uint32_t lr) { plat_last_exception[0] = kind; plat_last_exception[1] = lr; for (;;) { } }   /* no watchdog feed: the stock watchdog policy resets the unit */
#ifdef __arm__
#define CP15_W(op, v) __asm__ volatile (op :: "r"(v) : "memory")
void plat_mmu_enable(uint32_t *table)
{
    uint32_t r, z = 0;
    CP15_W("mcr p15, 0, %0, c7, c7, 0", z);                       /* DEVIATION: invalidate I+D caches before enabling */
    CP15_W("mcr p15, 0, %0, c2, c0, 0", (uint32_t)table);
    CP15_W("mcr p15, 0, %0, c7, c10, 4", z); CP15_W("mcr p15, 0, %0, c8, c6, 0", z); CP15_W("mcr p15, 0, %0, c8, c5, 0", z);
    CP15_W("mcr p15, 0, %0, c3, c0, 0", 1u);
    __asm__ volatile ("mrc p15, 0, %0, c1, c0, 0" : "=r"(r)); r |= 1u; CP15_W("mcr p15, 0, %0, c1, c0, 0", r);
    r |= 0x1000u; CP15_W("mcr p15, 0, %0, c1, c0, 0", r);
    r |= 4u; CP15_W("mcr p15, 0, %0, c1, c0, 0", r);
}
void plat_vectors_install(void)
{
    extern void _start(void), vec_und(void), vec_swi(void), vec_pabt(void), vec_dabt(void), vec_res(void), vec_irq(void), vec_fiq(void);
    uint32_t v[16], a[8] = { (uint32_t)&_start, (uint32_t)&vec_und, (uint32_t)&vec_swi, (uint32_t)&vec_pabt, (uint32_t)&vec_dabt, (uint32_t)&vec_res, (uint32_t)&vec_irq, (uint32_t)&vec_fiq };
    plat_vectors_image(v, a);
    for (unsigned i = 0; i < 16; i++) { uint32_t a = i * 4u; __asm__ volatile ("str %1, [%0]" :: "r"(a), "r"(v[i]) : "memory"); }
}
#endif
