/* Minimal V10 diagnostic firmware: UART2 text only. NOT claimed to boot — hardware assumptions are listed below and unverified.
 * Register sequence follows the stock uart_init as reconstructed by H1BAN (upstream handwritten/uart_init.c, @0x80003448 in 2.0.5):
 * CCU_BUS_CLK_GATING2 bit22, CCU_BUS_SOFT_RST2 bit22 toggle, FCR 0x37, DLAB divisor, LCR 8N1. PIO setup uses the public F1C100s
 * layout (port D cfg1 field = pin*4) because stock gpio_init is not linked here.
 * Assumptions (I/P): PLL/APB clocks are left by boot0 as in stock (divisor 55 for 115200 requires UART clock 102 MHz);
 * PD13/PD14 function 3 is UART2 with TX on one of them (stock comment: TX pin unconfirmed); LCD, keys, power latch: NOT implemented. */
#include <stdint.h>
#define REG32(a) (*(volatile uint32_t *)(a))
#define CCU_BUS_CLK_GATING2 REG32(0x01C20068u)
#define CCU_BUS_SOFT_RST2   REG32(0x01C202D0u)
#define PD_CFG1             REG32(0x01C2086Cu + 4u)       /* pins 8..15 (M: port D regs start at 0x01C2086C, S from stock literal) */
typedef struct { volatile uint32_t thr_dll, ier_dlh, fcr, lcr, mcr, lsr; } Uart;
#define UART2 ((Uart *)0x01C25800u)
#define LSR_THRE (1u << 5)
static void uart2_init(uint32_t divisor)
{
    PD_CFG1 = (PD_CFG1 & ~((7u << 20) | (7u << 24))) | (3u << 20) | (3u << 24);   /* PD13, PD14 -> function 3 */
    CCU_BUS_CLK_GATING2 |= 1u << 22;
    CCU_BUS_SOFT_RST2   &= ~(1u << 22);
    CCU_BUS_SOFT_RST2   |=  (1u << 22);
    UART2->ier_dlh = 0; UART2->fcr = 0x37; UART2->mcr = 0;
    UART2->lcr |= 0x80; UART2->thr_dll = divisor & 0xFF; UART2->ier_dlh = (divisor >> 8) & 0xFF; UART2->lcr &= ~0x80u;
    UART2->lcr = (UART2->lcr & ~0x1Fu) | 3u;                                       /* 8N1 */
}
static void uart2_puts(const char *s) { for (; *s; s++) { while (!(UART2->lsr & LSR_THRE)) {} UART2->thr_dll = (uint8_t)*s; } }
int main(void)
{
    uart2_init(55u);                                   /* (408e6/4)/115200/16 = 55.3 -> 55, same as stock */
    for (;;) { uart2_puts("DSO2512G minimal V10 (unvalidated build)\r\n"); for (volatile uint32_t i = 0; i < 20000000u; i++) {} }
}
