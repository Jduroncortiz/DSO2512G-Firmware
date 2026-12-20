/* V10-R13: READ-ONLY access to the SPI0 NOR flash (W25Q32JV, 4 MiB). Evidence: stock read path 0x80020C50 (S): chip select assert (0x8001CB70), 4-byte command
 * {0x03, A23-16, A15-8, A7-0}, burst read in <=64-byte chunks (0x8001CB84), deassert (0x8001CB58); controller init 0x8001C9E8 -> 0x8001CA88.
 * STRUCTURAL READ-ONLY GUARANTEE: the only opcode this module can place in the TX FIFO is NOR_RO_OP_READ (0x03). The transmit buffer is private and built from that
 * constant; there is no public transmit function, no write-enable, page-program, erase, status-write or any other opcode in this translation unit, and no
 * future programming code may be added here (a programming driver, if ever authorised, belongs in a separate unit). The stock "busy" pre-check
 * (0x80020F00) only queries the status register after a previous program/erase set its cached busy flag (RAM 0x8009E2C4, S); a read-only firmware never sets it,
 * so no status command is issued either.
 * Differences from stock (all deliberate): bounded waits, explicit errors, address/length bounds (stock has none), chip select always released.
 * NOT hardware validated; no flash access was performed at any time. */
#ifndef V10_NOR_RO_H
#define V10_NOR_RO_H
#include <stdint.h>
#define NOR_RO_OP_READ 0x03u
#define NOR_RO_SIZE    0x400000u            /* W25Q32JV: 32 Mbit */
enum { NOR_RO_OK = 0, NOR_RO_ERR_RANGE = -70, NOR_RO_ERR_XFER = -71, NOR_RO_ERR_INIT = -72 };
int nor_ro_init(void);                                           /* pin mux PC0-PC3 function 2 + SPI0 controller (CCR CDR2=3, mode 0) as stock 0x8001C9E8 */
int nor_ro_read(uint32_t addr, uint8_t *buf, uint32_t len);      /* len>=1, addr+len<=NOR_RO_SIZE, buf!=NULL; buf is untouched content on error and MUST NOT be used */
#endif
