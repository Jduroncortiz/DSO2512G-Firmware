/* F1C100s SPI master (processor level). Register use follows the stock driver: init 0x8001CA38 (SPI1) / 0x8001C9E8 (SPI0) -> 0x8001CA88,
 * CS control 0x8001CB70 (assert) / 0x8001CB58 (deassert), transfer engine 0x8001CB84 (<=64-byte bursts). Tags: S = read from stock disassembly; code here is R + H only (community_release/EVIDENCE_CLASSES.md).
 * Differences from stock: every wait is bounded and failures are returned (stock polls without limit). The poll budget is a software
 * iteration count, NOT a calibrated time. */
#ifndef F1C100S_SPI_H
#define F1C100S_SPI_H
#include <stdint.h>
#define F1C_SPI0_BASE 0x01C05000u
#define F1C_SPI1_BASE 0x01C06000u
#define F1C_SPI_GCR 0x04u   /* bit31 soft reset (self-clearing), bit1 EN, bit0 MASTER (stock writes 0x80000003, V) */
#define F1C_SPI_TCR 0x08u   /* bit31 XCH, bit7 SS_LEVEL, bit6 SS_OWNER, bit5:4 SS_SEL, bit2 SPOL, bit1 CPOL, bit0 CPHA, bit12 SDC (stock composes 0x44|...) */
#define F1C_SPI_FCR 0x18u   /* stock writes 0x80008000 (FIFO resets) */
#define F1C_SPI_FSR 0x1Cu   /* low byte = RX FIFO level (stock waits on it) */
#define F1C_SPI_CCR 0x24u   /* bit12 DRS (stock sets), low byte = CDR2 */
#define F1C_SPI_MBC 0x30u
#define F1C_SPI_MTC 0x34u
#define F1C_SPI_BCC 0x38u
#define F1C_SPI_TXD 0x200u
#define F1C_SPI_RXD 0x300u
enum { F1C_SPI_OK = 0, F1C_SPI_TIMEOUT = -1, F1C_SPI_RANGE = -2 };
typedef struct {
    uint32_t base;          /* F1C_SPI0_BASE / F1C_SPI1_BASE */
    uint32_t clk_gate_bit;  /* CCU BUS_CLK_GATING_REG0 (0x01C20060): SPI0 bit20, SPI1 bit21 (S: 0x8001CA94-0x8001CAA8) */
    uint32_t rst_bit;       /* CCU BUS_SOFT_RST_REG0 (0x01C202C0): same bit positions (S literal 0x8001CB34) */
    uint32_t cpol, cpha, sdc;
    uint32_t cdr2;          /* CCR low byte; stock SPI1 value 9, SPI0 value 3 (S) */
    uint32_t poll_budget;   /* max iterations of any wait loop */
} f1c_spi_t;
extern const f1c_spi_t f1c_spi_stock_spi1;   /* values programmed by stock 0x8001CA38 (S): base 0x01C06000, cdr2 9, mode 0 */
int  f1c_spi_init(const f1c_spi_t *s);
void f1c_spi_cs(const f1c_spi_t *s, int assert_cs);
/* Full-duplex burst: tx may be NULL (transmit nothing, clock len bytes in), rx may be NULL (discard). len any size (chunks of <=64). */
int  f1c_spi_xfer(const f1c_spi_t *s, const uint8_t *tx, uint8_t *rx, uint32_t len);
#endif
