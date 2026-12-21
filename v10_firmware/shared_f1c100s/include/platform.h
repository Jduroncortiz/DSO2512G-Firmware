/* V10-R19 platform initialisation (Strategy A: boot0 has initialised DRAM and loaded this image; everything below is what the STOCK application itself does first).
 * Evidence S: clock 0x80003254, MMU 0x8001D5DC (+CP15 helpers 0x80005700..0x80005774), PE6 0x8001A17C, watchdog 0x800047C4/0x800047F8, LRADC 0x80014BC0; each register
 * sequence is Unicorn-equal (tests/emu_diff_r19_platform.py) except where a DEVIATION is marked. Generic F1C100s register meanings are ASSUMPTIONS (marked A). NOT run on hardware. */
#ifndef PLATFORM_H
#define PLATFORM_H
#include <stdint.h>
#define PLAT_CCU_PLL_CPU  0x01C20000u   /* stock RMW: (r & 0xFFFCE0CC) | 0x1000 (N=17 -> 408 MHz, A) | 0x80000000 (enable), then wait bit 28 (lock, A) <= 0xFFF reads */
#define PLAT_CCU_CPU_SRC  0x01C20050u   /* 0x00020000: CPU source = PLL_CPU (A) */
#define PLAT_CCU_BUS_CFG  0x01C20054u   /* 0x00012110 (A: AHB/APB dividers) */
#define PLAT_CCU_STAB0    0x01C20200u   /* 0x1FF (A: PLL stable time) */
#define PLAT_CCU_STAB1    0x01C20204u
#define PLAT_WDOG_CTRL    0x01C20CB0u   /* restart key 0x14AF written by stock feed */
#define PLAT_WDOG_CFG     0x01C20CB4u   /* |= 1 (A: reset on timeout) */
#define PLAT_WDOG_MODE    0x01C20CB8u   /* interval 0xB << 4, enable bit 0 */
#define PLAT_WDOG_INTV    0xBu          /* stock value; the timeout in seconds is a generic-manual ASSUMPTION (16 s) */
#define PLAT_LRADC_CTRL   0x01C23400u   /* stock RMW: (r & 0x00FFC082) | 0x02000261 */
#define PLAT_LRADC_DATA0  0x01C2340Cu
#define PLAT_TTB_ENTRIES  4096u
#define PLAT_DRAM_BASE    0x80000000u
#define PLAT_DRAM_SIZE    0x02000000u   /* 32 MiB: stock maps 0x80000000..0x81FFFFFF cacheable write-through */
int  plat_clock_init(void);                                   /* 408 MHz exactly as stock; returns 0 or -1 when the lock wait times out */
void plat_wdog_feed(void);                                    /* writes the restart key; harmless when the watchdog is disabled (A) */
void plat_wdog_enable(void);                                  /* stock sequence; DEVIATION: interval bits are cleared before the value is set */
void plat_lradc_init(void);
void plat_mmu_table(uint32_t t[PLAT_TTB_ENTRIES]);            /* flat identity map; DRAM write-through cacheable (C=1,B=0), everything else uncached; AP=3, domain 0 */
void plat_mmu_enable(uint32_t *table);                        /* stock order: TTB, drain+TLB flush, domain 1, MMU, I-cache, D-cache; DEVIATION: caches invalidated first. ARM only */
void plat_latch_assert(void);                                 /* PE6 data high then output (config/set order deviates from stock only in avoiding a low glitch); role of PE6 is U. R20: main reproduces the stock high-low-high pulse */
void plat_latch_release(void);                                /* PE6 low (stock low-battery / auto-off tail); NOT called by default */
void plat_vectors_image(uint32_t v[16], const uint32_t addr[8]);   /* 8 x ldr pc + 8 literals at 0x0 (stock copies a block there) */
void plat_vectors_install(void);                  /* ARM only: writes the 64-byte block at physical address 0 */
void plat_exception(uint32_t kind, uint32_t lr);              /* C handler: records and parks without feeding the watchdog */
extern volatile uint32_t plat_last_exception[2];
#endif
