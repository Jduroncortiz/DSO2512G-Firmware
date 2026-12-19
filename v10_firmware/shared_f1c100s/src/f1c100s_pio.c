#include "f1c100s_pio.h"
#ifndef F1C_HOST_TEST
uint32_t f1c_rd32(uint32_t a) { return *(volatile uint32_t *)(uintptr_t)a; }
void f1c_wr32(uint32_t a, uint32_t v) { *(volatile uint32_t *)(uintptr_t)a = v; }
uint8_t f1c_rd8(uint32_t a) { return *(volatile uint8_t *)(uintptr_t)a; }
void f1c_wr8(uint32_t a, uint8_t v) { *(volatile uint8_t *)(uintptr_t)a = v; }
#endif
void f1c_pio_config(unsigned port, uint32_t mask, unsigned mode, unsigned pull)
{
    for (unsigned r = 0; r < 3; r++) {                       /* pins 0-7, 8-15, 16-23 (stock handles the same three registers) */
        uint32_t m = (mask >> (8 * r)) & 0xFFu, v;
        if (!m) continue;
        v = f1c_rd32(F1C_PIO_CFG(port, r));
        for (unsigned p = 0; p < 8; p++) if (m & (1u << p)) { v &= ~(0xFu << (4 * p)); v |= (mode & 0xFu) << (4 * p); }
        f1c_wr32(F1C_PIO_CFG(port, r), v);
    }
    for (unsigned r = 0; r < 2; r++) {
        uint32_t m = (mask >> (16 * r)) & 0xFFFFu, v;
        if (!m) continue;
        v = f1c_rd32(F1C_PIO_PUL(port, r));
        for (unsigned p = 0; p < 16; p++) if (m & (1u << p)) { v &= ~(3u << (2 * p)); v |= (pull & 3u) << (2 * p); }
        f1c_wr32(F1C_PIO_PUL(port, r), v);
    }
}
void f1c_pio_set(unsigned port, uint32_t mask)   { f1c_wr32(F1C_PIO_DAT(port), f1c_rd32(F1C_PIO_DAT(port)) | mask); }
void f1c_pio_clear(unsigned port, uint32_t mask) { f1c_wr32(F1C_PIO_DAT(port), f1c_rd32(F1C_PIO_DAT(port)) & ~mask); }
uint32_t f1c_pio_read(unsigned port)             { return f1c_rd32(F1C_PIO_DAT(port)); }
void f1c_pio_write(unsigned port, uint32_t v)    { f1c_wr32(F1C_PIO_DAT(port), v); }
