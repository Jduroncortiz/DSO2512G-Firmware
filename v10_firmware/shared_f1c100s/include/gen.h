/* V10-R17 native signal generator (DDS, 256 x u16 wave table). Evidence: S stock 0x8000FCFC/0x8000FD68/0x8000FDBC/0x80021AC0/0x80021584;
 * R reconstructed here; H arithmetic/table equivalence vs stock under Unicorn (tests/emu_diff_r17_gen.py); U electrical behaviour, FPGA meaning of reg 0x11.
 * NOT physically validated. Output is DISABLED by default; nothing here runs at startup. Table type 6 uses a stock ROM table that is never shipped:
 * it is supplied at build time from the local stock body (tools/extract_gen_rom.py) or the type is reported unsupported. */
#ifndef GEN_H
#define GEN_H
#include <stdint.h>
#include "acq_ctrl.h"
#define GEN_REG_DDS   0x10u   /* S: frequency word, also table data port while reg6 bit2 set */
#define GEN_REG_DUTY  0x11u   /* S: duty threshold (also boot link self-test register) */
#define GEN_R6_OUT    0x02u   /* S: reg6 bit1 output enable */
#define GEN_R6_TBL    0x04u   /* S: reg6 bit2 table write mode */
#define GEN_NTYPES    8
#define GEN_TYPE_OFF  0xFF
enum gen_status { GEN_OK = 0, GEN_ERR_ARG = -1, GEN_ERR_UNSUP = -2, GEN_ERR_HW = -3, GEN_ERR_FAULT = -4 };
struct gen_cfg {              /* stock s[0xFA], s[0xFC], s[0x100], s[0x104], s[0x108] */
    uint8_t  enable;          /* 0 at start, always */
    uint8_t  type;            /* 0 sine 1 square 2 triangle 3 sawtooth 4 half-sine 5 |sine| 6 stock ROM 7 noise */
    uint32_t duty;            /* permille, UI range 10..990 */
    uint32_t freq01;          /* 0.1 Hz units */
    uint32_t amp;             /* stock token: 3010, 3000, 2510 (default), 2500, 1 */
};
struct gen_state {
    struct gen_cfg cfg;
    int      fault;           /* last hardware error (0 = none); latches output off until gen_clear_fault */
    uint32_t prng;
    const uint8_t *rom;       /* optional 256-byte stock table (type 6) */
};
void     gen_init(struct gen_state *g, const uint8_t *rom256);                 /* defaults: sine, 500, 1.00 kHz, token 2510, disabled; no hardware access */
uint32_t gen_freq_word(uint32_t freq01);                                       /* 0x8000FCFC reg 0x10 */
uint32_t gen_duty_word(uint32_t duty);                                         /* 0x8000FCFC reg 0x11 */
uint32_t gen_max_freq01(uint8_t type);                                         /* 0x80021584 limits: sine 10 MHz, others 2 MHz */
int      gen_table_build(struct gen_state *g, uint8_t type, uint16_t out[256]);/* 0x80021AC0 incl. amplitude scaling; GEN_ERR_UNSUP for unknown types / missing ROM */
int      gen_table_load(const struct fpga_ops *o, struct acq_hw_shadow *sh, const uint16_t t[256], uint32_t f01, uint32_t duty); /* 0x8000FDBC */
int      gen_set_freq_duty(const struct fpga_ops *o, uint32_t f01, uint32_t duty);                                                /* 0x8000FCFC */
int      gen_enable(const struct fpga_ops *o, struct acq_hw_shadow *sh, struct gen_state *g);   /* table (output off) -> freq/duty -> bit1 set */
int      gen_disable(const struct fpga_ops *o, struct acq_hw_shadow *sh, struct gen_state *g);  /* zero table, bit1 clear (stock 0x8000FD68) */
void     gen_clear_fault(struct gen_state *g);
#endif
