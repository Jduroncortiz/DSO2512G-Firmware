/* Allwinner F1C100s PIO (GPIO) block: processor-level, board independent.
 * Register layout follows the F1C100s user manual and was cross-checked against the stock helper gpio_config() 0x80010E74
 * (CFG: 4 bits/pin, 8 pins per register at +0x00..+0x0C; DAT +0x10; PUL: 2 bits/pin at +0x1C/+0x20) and the port bases it is called with
 * (PD 0x01C2086C, PE 0x01C20890, PF 0x01C208B4 => stride 0x24). */
#ifndef F1C100S_PIO_H
#define F1C100S_PIO_H
#include <stdint.h>
#define F1C_PIO_BASE   0x01C20800u
#define F1C_PORT_A 0
#define F1C_PORT_B 1
#define F1C_PORT_C 2
#define F1C_PORT_D 3
#define F1C_PORT_E 4
#define F1C_PORT_F 5
#define F1C_PIO_PORT(n) (F1C_PIO_BASE + 0x24u * (n))
#define F1C_PIO_CFG(n,i) (F1C_PIO_PORT(n) + 4u * (i))
#define F1C_PIO_DAT(n)   (F1C_PIO_PORT(n) + 0x10u)
#define F1C_PIO_PUL(n,i) (F1C_PIO_PORT(n) + 0x1Cu + 4u * (i))
enum { F1C_PULL_NONE = 0, F1C_PULL_UP = 1, F1C_PULL_DOWN = 2 };
enum { F1C_MODE_IN = 0, F1C_MODE_OUT = 1 };            /* 2..7 = alternate functions (e.g. 4 for PWM on PE12/PF5, V10) */
/* Register access is routed through one pair of functions so the host tests can substitute a recording memory (F1C_HOST_TEST). */
uint32_t f1c_rd32(uint32_t addr);
void     f1c_wr32(uint32_t addr, uint32_t v);
uint8_t  f1c_rd8(uint32_t addr);        /* byte access: FIFO data ports (SPI TXD/RXD, UART THR/RBR) must be accessed with the width the stock code uses (strb/ldrb) */
void     f1c_wr8(uint32_t addr, uint8_t v);
void f1c_pio_config(unsigned port, uint32_t mask, unsigned mode, unsigned pull);  /* same field semantics as stock 0x80010E74 (drive strength not set) */
void f1c_pio_set(unsigned port, uint32_t mask);        /* DAT |= mask  (stock 0x80010EC0) */
void f1c_pio_clear(unsigned port, uint32_t mask);      /* DAT &= ~mask (stock 0x80010EB0) */
uint32_t f1c_pio_read(unsigned port);
void f1c_pio_write(unsigned port, uint32_t v);
#endif
