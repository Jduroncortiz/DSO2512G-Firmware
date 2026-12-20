/* V10 timebase register word: reconstruction of stock fpga_timebase 0x8000FA28 (void, no arguments; reads RAM word W=0x8009E2FC (initial 250,000,000),
 * s[0xD0] low 32 bits (D) and s[2] (CH-B flag); writes FPGA register 7 once). Evidence: stock disassembly + differential run of the stock routine in an
 * ARM model (tests/emu_diff_r10.py). NOT hardware validated. Meaning of W/D (sample clock / sample rate in Hz) is I, the arithmetic is S/R. */
#ifndef ACQ_TIMEBASE_H
#define ACQ_TIMEBASE_H
#include <stdint.h>
#include "fpga_if.h"
#define ACQ_TB_ERR_DIV0 (-20)   /* D==0: the stock unsigned divide helper is called with a zero divisor; behaviour not reconstructed (U) */
#define ACQ_TB_REG7_DEFAULT_CLOCK 250000000u   /* initial stock value of RAM word 0x8009E2FC (from the decompressed RW image) */
/* Pure computation. chb is s[2]; values other than 0/1 give word 0 exactly as stock does. */
int acq_timebase_word(uint32_t clk_w, uint32_t rate_d, uint8_t chb, uint32_t *word);
/* Writes reg 7 once (stock: tail call to fpga_write_reg(7,word)). */
int acq_timebase_apply(const struct fpga_ops *o, uint32_t clk_w, uint32_t rate_d, uint8_t chb);
#endif
