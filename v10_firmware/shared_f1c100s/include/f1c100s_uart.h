/* F1C100s 16550-style UART (processor level). Initialisation mirrors the stock routine uart_init 0x80003448 (S), as called by the stock main at
 * 0x800154F4 with (index 2, 408000000, 115200, 0): clock gate CCU+0x68 bit (20+n), reset CCU+0x2D0 bit (20+n), FCR=0x37, MCR=0, LCR 8N1 (UART0 only: even
 * parity), divisor = ((clk>>2)/baud)>>4. The "clk>>2" source frequency is an INFERENCE from that formula (UART clock = CPU clock/4 as assumed by stock code), not a measurement.
 * Differences: IER stays 0 (polled TX only; stock writes IER=1) and every wait is bounded. */
#ifndef F1C100S_UART_H
#define F1C100S_UART_H
#include <stdint.h>
#define F1C_UART_BASE(n) (0x01C25000u + 0x400u * (n))
enum { F1C_UART_OK = 0, F1C_UART_TIMEOUT = -1, F1C_UART_RANGE = -2 };
uint32_t f1c_uart_divisor(uint32_t clk_hz, uint32_t baud);               /* stock formula, 0 if baud==0 or result==0 or >0xFFFF */
int f1c_uart_init(unsigned n, uint32_t clk_hz, uint32_t baud);            /* pin multiplexing is board-specific and must be done first */
int f1c_uart_putc(unsigned n, uint8_t c, uint32_t poll_budget);          /* waits LSR.THRE (bit 5) at +0x14 */
int f1c_uart_puts(unsigned n, const char *s, uint32_t poll_budget);
#endif
