/* Logical CPU<->FPGA interface. Two physical transports exist and are NOT merged: V10 = SPI1 serial frames (boards/v10_pcb1011/board_fpga.c, V),
 * V9.x = parallel bus (skysurf R11/R12 analysis; no driver here). Register numbers/semantics come from the stock V10 routines; nothing is claimed for V9. */
#ifndef FPGA_IF_H
#define FPGA_IF_H
#include <stdint.h>
#include <stddef.h>
enum { FPGA_OK = 0, FPGA_ERR_TIMEOUT = -1, FPGA_ERR_RANGE = -2, FPGA_ERR_STATE = -3 };
struct fpga_ops {
    int (*reg_write)(uint8_t reg, uint32_t val);          /* 7-bit register, 32-bit value */
    int (*reg_read)(uint8_t reg, uint32_t *val);
    int (*burst_begin)(uint8_t reg);                      /* select a streaming register; transport keeps the frame open */
    int (*burst_read)(uint8_t *dst, uint32_t len);
    int (*burst_end)(void);
    int (*delay_us)(uint32_t us);
};
/* Sample-block readout parameters (stock 0x8000F7DC, V). */
struct fpga_sample_req {
    uint8_t  *dst;
    uint32_t  start;        /* r1: start address word (doubled by the stock code when channel B is enabled) */
    uint32_t  count;        /* r2: bytes; transferred as floor(count/1000) blocks of 1000 plus a remainder */
    uint8_t   single;       /* stock: (chB_enable==1 && r3==0) -> reg2 bit3 */
    uint8_t   chb_enable;   /* settings[2] == 1 */
    uint32_t  param;        /* stack argument: reg 0x16 = param-1, inter-block delay 20*param us (units U) */
};
/* Reconstruction of 0x8000F7DC. reg2_shadow is the byte at 0x8009E338 (bit5 = capture/readout active, bit3 = single flag). */
int fpga_sample_read(const struct fpga_ops *o, uint8_t *reg2_shadow, const struct fpga_sample_req *rq);
#endif
