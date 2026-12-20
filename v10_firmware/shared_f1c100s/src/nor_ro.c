#include "nor_ro.h"
#include "f1c100s_spi.h"
#include "f1c100s_pio.h"
static const f1c_spi_t spi0 = { F1C_SPI0_BASE, 1u << 20, 1u << 20, 0, 0, 0, 3, 2000000u };   /* values programmed by stock 0x8001C9E8 (S): base 0x01C05000, cdr2 3, mode 0 */
int nor_ro_init(void)
{
    f1c_pio_config(F1C_PORT_C, 0xFu, 2, F1C_PULL_NONE);   /* stock: gpio_config(0x01C20848, 0xF, 2, <r3 not set by 0x8001C9E8: caller dependent, U>, ...) */
    return f1c_spi_init(&spi0) ? NOR_RO_ERR_INIT : NOR_RO_OK;
}
int nor_ro_read(uint32_t addr, uint8_t *buf, uint32_t len)
{
    uint8_t cmd[4]; int r;
    if (!buf || !len || addr >= NOR_RO_SIZE || len > NOR_RO_SIZE - addr) return NOR_RO_ERR_RANGE;
    cmd[0] = NOR_RO_OP_READ; cmd[1] = (uint8_t)(addr >> 16); cmd[2] = (uint8_t)(addr >> 8); cmd[3] = (uint8_t)addr;
    f1c_spi_cs(&spi0, 1);
    r = f1c_spi_xfer(&spi0, cmd, 0, 4);
    if (!r) r = f1c_spi_xfer(&spi0, 0, buf, len);
    f1c_spi_cs(&spi0, 0);
    return r ? NOR_RO_ERR_XFER : NOR_RO_OK;
}
