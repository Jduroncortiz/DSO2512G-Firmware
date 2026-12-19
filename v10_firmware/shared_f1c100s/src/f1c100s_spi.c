#include "f1c100s_spi.h"
#include "f1c100s_pio.h"
#define CCU_GATE0 0x01C20060u
#define CCU_RST0  0x01C202C0u
const f1c_spi_t f1c_spi_stock_spi1 = { F1C_SPI1_BASE, 1u << 21, 1u << 21, 0, 0, 0, 9, 2000000u };
static uint32_t R(const f1c_spi_t *s, uint32_t o) { return f1c_rd32(s->base + o); }
static void W(const f1c_spi_t *s, uint32_t o, uint32_t v) { f1c_wr32(s->base + o, v); }
int f1c_spi_init(const f1c_spi_t *s)
{
    f1c_wr32(CCU_GATE0, f1c_rd32(CCU_GATE0) | s->clk_gate_bit);       /* stock: read-modify-write OR (S) */
    f1c_wr32(CCU_RST0,  f1c_rd32(CCU_RST0)  | s->rst_bit);
    W(s, F1C_SPI_GCR, 0x80000003u);                                    /* soft reset + master + enable (S) */
    for (uint32_t n = s->poll_budget; R(s, F1C_SPI_GCR) & 0x80000000u; )
        if (!n--) return F1C_SPI_TIMEOUT;
    W(s, F1C_SPI_TCR, (s->cpha) | (s->sdc << 12) | (0x44u | (s->cpol << 1)));   /* stock: handle[12] | handle[4]<<12 | (0x44 | handle[8]<<1) (S) */
    W(s, F1C_SPI_FCR, 0x80008000u);                                    /* TX/RX FIFO reset (S) */
    W(s, F1C_SPI_CCR, s->cdr2 | 0x1000u);                              /* DRS=1, CDR2 (S) */
    return F1C_SPI_OK;
}
void f1c_spi_cs(const f1c_spi_t *s, int assert_cs)
{
    uint32_t t = R(s, F1C_SPI_TCR) & ~0xB0u;                           /* stock: bic #0xB0 (S) */
    W(s, F1C_SPI_TCR, assert_cs ? t : (t | 0x80u));                    /* deassert = SS_LEVEL set (S 0x8001CB58) */
}
int f1c_spi_xfer(const f1c_spi_t *s, const uint8_t *tx, uint8_t *rx, uint32_t len)
{
    while (len) {
        uint32_t n = len > 64u ? 64u : len;                            /* FIFO depth 64 as in stock (S) */
        W(s, F1C_SPI_MBC, n);
        W(s, F1C_SPI_MTC, tx ? n : 0u);
        W(s, F1C_SPI_BCC, tx ? n : 0u);
        for (uint32_t i = 0; tx && i < n; i++) f1c_wr8(s->base + F1C_SPI_TXD, tx[i]);   /* byte store, as stock strb (S 0x8001CBD8) */
        W(s, F1C_SPI_TCR, R(s, F1C_SPI_TCR) | 0x80000000u);            /* XCH */
        for (uint32_t b = s->poll_budget; (R(s, F1C_SPI_FSR) & 0xFFu) < n; )
            if (!b--) return F1C_SPI_TIMEOUT;
        for (uint32_t i = 0; i < n; i++) { uint8_t v = f1c_rd8(s->base + F1C_SPI_RXD); if (rx) *rx++ = v; }
        if (tx) tx += n;
        len -= n;
    }
    return F1C_SPI_OK;
}
