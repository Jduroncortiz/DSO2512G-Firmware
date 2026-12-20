/* V10 (V2.0.5-III) capture-control register layer: reconstructed from stock routines, host-tested and differentially checked against the stock
 * routines in an ARM emulator (tests/emu_diff_r9.py). Evidence tags: S stock disassembly, R reconstructed, I inference, U unknown. NOT hardware validated.
 * Stock routine -> function here:
 *   0x8000F22C fpga_cmd_init        -> acq_cmd_init           reg1 <- 1
 *   0x8000F7D0 fpga_cmd_start_capture -> acq_cmd_start        reg1 <- 0x40
 *   0x8000FC4C fpga_cmd_force_trigger -> acq_cmd_force_trigger reg1 <- 0x80
 *   0x8000F6AC fpga_setup_capture   -> acq_setup_capture
 *   0x8000F660 fpga_get_trigger_pos -> acq_get_trigger_pos
 *   0x8000FC58 fpga_set_trigger     -> acq_trigger_word / acq_write_trigger     (reg5)
 *   0x8000F900 fpga_apply_config    -> acq_reg2_compose + acq_apply_window_regs (timebase call 0x8000FA28 NOT reconstructed, U)
 *   0x80005F00 fpga_arm / 0x80009660 fpga_stop_if_timeout -> acq_arm_reg / acq_disarm_reg (timer logic is the session's job)
 *   0x800134F4 / 0x8001350C          -> acq_status() bit1 / bit0 of reg 0x0F (semantics I)
 * Shadow bytes are the stock RAM bytes 0x8009E338 (reg2 shadow), +1 (reg6 shadow), +2 (armed flag). */
#ifndef ACQ_CTRL_H
#define ACQ_CTRL_H
#include <stdint.h>
#include "fpga_if.h"
#define ACQ_REG_CMD     0x01u   /* command strobes (S) */
#define ACQ_REG_CTRL2   0x02u
#define ACQ_REG_START   0x03u   /* capture start address word */
#define ACQ_REG_TRIG    0x05u   /* trigger levels/enable word (S write; field meaning I) */
#define ACQ_REG_ARM     0x06u
#define ACQ_REG_TBASE   0x07u   /* written by 0x8000FA28 (not reconstructed) */
#define ACQ_REG_WIN_B   0x08u   /* s[0xDC] (<<1 if CH-B) + 0x400 */
#define ACQ_REG_TRIGPOS 0x09u   /* read by acq_get_trigger_pos */
#define ACQ_REG_DEPTH   0x0Bu   /* f2u(F*(chb?1:0.5) - 1.0) */
#define ACQ_REG_COUNT   0x0Cu   /* window points n */
#define ACQ_REG_WIN_A   0x0Eu   /* s[0xD8] (<<1 if CH-B) + 0x400 */
#define ACQ_REG_STATUS  0x0Fu
#define ACQ_CMD_INIT    0x01u
#define ACQ_CMD_REG2_A  0x02u   /* issued by apply_config after window regs (meaning U) */
#define ACQ_CMD_REG2_B  0x04u
#define ACQ_CMD_LATCH   0x10u   /* last write of setup_capture (meaning U) */
#define ACQ_CMD_START   0x40u
#define ACQ_CMD_FORCE   0x80u
struct acq_hw_shadow { uint8_t reg2, reg6, armed; };          /* stock 0x8009E338.. */
/* Subset of the stock settings block (base 0x801B1FB8) that these routines read. Offsets are stock byte offsets. */
struct acq_cfg {
    uint8_t  mode;          /* s[0x00] */
    uint8_t  chb_enable;    /* s[0x02]: ==1 doubles addresses, selects CH-B layout */
    int32_t  ring_size;     /* s[0x10] */
    int32_t  ring_tail;     /* s[0x30] */
    int32_t  ring_head;     /* s[0x44] */
    uint32_t mult_bits;     /* s[0xE4] IEEE-754 single bits */
    uint16_t win_first;     /* s[0xE0] */
    uint16_t win_last;      /* s[0xE2] */
    uint8_t  flag_ed;       /* s[0xED] */
    uint8_t  flag_ee;       /* s[0xEE] */
    uint8_t  flag_157;      /* s[0x157] */
    uint32_t win_a, win_b;  /* s[0xD8], s[0xDC] */
    uint32_t trig_wrap;     /* RAM word 0x8009E300 */
};
/* Pure helpers */
int      acq_f32_scale_sub1_to_u32(uint32_t bits, int halve, uint32_t *out);   /* f2u(F*(halve?0.5:1) - 1.0); FPGA_ERR_RANGE where the stock float path is not established (F<1, F>=2^24, sign/exp edge cases) */
int32_t  acq_start_index(const struct acq_cfg *c);                             /* ring start/clamp/zero selection of 0x8000F6AC incl. chB doubling; unmasked */
uint8_t  acq_reg2_compose(uint8_t shadow, const struct acq_cfg *c);            /* 0x8000F900: (shadow & ~0x47) | s[2] | s[0x157]<<6 | s[0xED]<<2 */
uint32_t acq_trigger_word(uint8_t en_b17, uint8_t b16, int16_t level);         /* 0x8000FC58: s[0x42]<<17 | s[0x40]<<16 | hi<<8 | lo, clamps 8..250 */
int      acq_f32_mul_trunc_u32(uint32_t n, uint32_t f_bits, uint32_t *out);          /* f2u(i2f(n)*F): IEEE single multiply (round-to-nearest-even) then truncation; n<=65536, F normal and >=0; else FPGA_ERR_RANGE */
/* Register sequences (each returns FPGA_OK or the first transport error; no write is issued if an argument check fails) */
int acq_cmd_init(const struct fpga_ops *o);
int acq_cmd_start(const struct fpga_ops *o);
int acq_cmd_force_trigger(const struct fpga_ops *o);
int acq_setup_capture(const struct fpga_ops *o, struct acq_hw_shadow *sh, const struct acq_cfg *c, unsigned flag);
int acq_get_trigger_pos(const struct fpga_ops *o, const struct acq_cfg *c, int32_t *pos);
int acq_write_trigger(const struct fpga_ops *o, uint8_t en_b17, uint8_t b16, int16_t level);
int acq_apply_reg2(const struct fpga_ops *o, struct acq_hw_shadow *sh, const struct acq_cfg *c);
int acq_apply_window_regs(const struct fpga_ops *o, const struct acq_cfg *c);  /* regs 0x0E, 0x08, then cmds 2 and 4 */
int acq_arm_reg(const struct fpga_ops *o, struct acq_hw_shadow *sh);
int acq_disarm_reg(const struct fpga_ops *o, struct acq_hw_shadow *sh);
int acq_status(const struct fpga_ops *o, int *trig_bit0, int *done_bit1);
#endif
