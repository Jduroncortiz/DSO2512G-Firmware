#include "f1c100s_uart.h"
#include "f1c100s_pio.h"
#define CCU_GATE2 0x01C20068u
#define CCU_RST2  0x01C202D0u
uint32_t f1c_uart_divisor(uint32_t clk_hz, uint32_t baud)
{
    if (!baud) return 0;
    uint32_t d = ((clk_hz >> 2) / baud) >> 4;
    return (d == 0 || d > 0xFFFFu) ? 0u : d;
}
int f1c_uart_init(unsigned n, uint32_t clk_hz, uint32_t baud)
{
    if (n > 2) return F1C_UART_RANGE;
    uint32_t d = f1c_uart_divisor(clk_hz, baud); if (!d) return F1C_UART_RANGE;
    uint32_t b = 1u << (20 + n), base = F1C_UART_BASE(n);
    f1c_wr32(CCU_GATE2, f1c_rd32(CCU_GATE2) | b);
    f1c_wr32(CCU_RST2, f1c_rd32(CCU_RST2) & ~b);          /* stock: clear then set (S 0x80003500-0x80003518) */
    f1c_wr32(CCU_RST2, f1c_rd32(CCU_RST2) | b);
    f1c_wr32(base + 0x04u, 0);                            /* IER = 0 (stock 1) */
    f1c_wr32(base + 0x08u, 0x37u);                        /* FCR (S) */
    f1c_wr32(base + 0x10u, 0);                            /* MCR */
    f1c_wr32(base + 0x0Cu, f1c_rd32(base + 0x0Cu) | 0x80u);        /* DLAB */
    f1c_wr32(base + 0x00u, d & 0xFFu);
    f1c_wr32(base + 0x04u, (d >> 8) & 0xFFu);
    f1c_wr32(base + 0x0Cu, f1c_rd32(base + 0x0Cu) & ~0x80u);
    uint32_t lcr = f1c_rd32(base + 0x0Cu) & ~0x1Fu;
    f1c_wr32(base + 0x0Cu, lcr | (n == 0 ? 0x18u : 0u) | 3u);
    return F1C_UART_OK;
}
int f1c_uart_putc(unsigned n, uint8_t c, uint32_t budget)
{
    if (n > 2) return F1C_UART_RANGE;
    uint32_t base = F1C_UART_BASE(n);
    while (!(f1c_rd32(base + 0x14u) & 0x20u)) if (!budget--) return F1C_UART_TIMEOUT;
    f1c_wr32(base, c);
    return F1C_UART_OK;
}
int f1c_uart_puts(unsigned n, const char *s, uint32_t budget)
{
    for (; *s; s++) { int r = f1c_uart_putc(n, (uint8_t)*s, budget); if (r) return r; }
    return F1C_UART_OK;
}
