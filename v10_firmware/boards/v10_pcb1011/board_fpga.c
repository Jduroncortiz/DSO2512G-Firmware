/* V10 SPI1 transport to the FPGA (S: stock 0x80015468 write, 0x800153F4 read, 0x800153C0/0x800153A0/0x800153B4 burst; SPI1 init 0x8001CA38).
 * Frame format (S):  write = [reg & 0x7F][val31..24][val23..16][val15..8][val7..0] (5 bytes, CS held for the whole frame)
 *                    read  = [reg | 0x80] then 4 bytes in, big-endian
 *                    burst = [reg | 0x80] (stock uses 0x8A), then n bytes in with CS held low; CS released by burst_end.
 * Pins: PE7..PE10 (mask 0x780) alternate function 4 (S 0x8001CA48); the assignment of CS/CLK/MOSI/MISO among them is by F1C100s pin function, not read from stock code (U). */
#include "board_pins.h"
#include "f1c100s_spi.h"
#include "f1c100s_timer.h"
#include "fpga_if.h"
#define V10_FPGA_SPI_PINS 0x780u
static const f1c_spi_t *spi = &f1c_spi_stock_spi1;
static int open_frame;
int v10_fpga_init(void)
{
    f1c_pio_config(F1C_PORT_E, V10_FPGA_SPI_PINS, 4, F1C_PULL_NONE);   /* pull setting in stock is an uninitialised register at the call site (U) */
    open_frame = 0;
    return f1c_spi_init(spi);
}
static int wr(uint8_t reg, uint32_t v)
{
    if (open_frame) return FPGA_ERR_STATE;
    uint8_t f[5] = { (uint8_t)(reg & 0x7Fu), (uint8_t)(v >> 24), (uint8_t)(v >> 16), (uint8_t)(v >> 8), (uint8_t)v };
    f1c_spi_cs(spi, 1);
    int r = f1c_spi_xfer(spi, f, 0, 5);
    f1c_spi_cs(spi, 0);
    return r;
}
static int rd(uint8_t reg, uint32_t *v)
{
    if (open_frame || !v) return FPGA_ERR_STATE;
    uint8_t c = (uint8_t)(reg | 0x80u), b[4];
    f1c_spi_cs(spi, 1);
    int r = f1c_spi_xfer(spi, &c, 0, 1);
    if (!r) r = f1c_spi_xfer(spi, 0, b, 4);
    f1c_spi_cs(spi, 0);
    if (!r) *v = ((uint32_t)b[0] << 24) | ((uint32_t)b[1] << 16) | ((uint32_t)b[2] << 8) | b[3];
    return r;
}
static int bb(uint8_t reg)
{
    if (open_frame) return FPGA_ERR_STATE;
    uint8_t c = (uint8_t)(reg | 0x80u);
    f1c_spi_cs(spi, 1);
    int r = f1c_spi_xfer(spi, &c, 0, 1);
    if (r) f1c_spi_cs(spi, 0); else open_frame = 1;
    return r;
}
static int br(uint8_t *d, uint32_t n) { return open_frame ? f1c_spi_xfer(spi, 0, d, n) : FPGA_ERR_STATE; }
static int be(void) { if (!open_frame) return FPGA_ERR_STATE; f1c_spi_cs(spi, 0); open_frame = 0; return FPGA_OK; }
const struct fpga_ops v10_fpga_ops = { wr, rd, bb, br, be, f1c_delay_us };
