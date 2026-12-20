/* V10 analogue front end (R12). Stock evidence (S = stock binary, differentially verified in the ARM model):
 *  - relay/attenuator control = 3-byte bit-banged shift register on PIO port D: data PD17, latch PD18, clock PD19 (0x80012934, stock writes to 0x01C2087C);
 *  - 32-bit shadow word at RAM 0x8009E2D8+8: CH-A bits 8..12 (0x800125D0), CH-B bits 17..21 (0x80012624), bit16 (0x80012914); other bits unidentified (kept 0);
 *  - gain flags from the volts/div word s[0x4C]/s[0x90] (0x800209CC); coupling bit from s[0x74]/s[0xB4];
 *  - vertical offset DACs: reg 0x13 = A | B<<12 (0x8000F9BC), values from 0x80008910 (A) / 0x80009368 (B) using calibration arrays at RAM 0x801F1300.
 * Pure arithmetic + an injected PD data-register access; no register name here is assumed: every operation is a transcription. NOT hardware validated. */
#ifndef FRONTEND_H
#define FRONTEND_H
#include <stdint.h>
#include "fpga_if.h"
#define FE_PD_DATA_DATA   0x00020000u   /* PD17 */
#define FE_PD_DATA_LATCH  0x00040000u   /* PD18 */
#define FE_PD_DATA_CLK    0x00080000u   /* PD19 */
#define FE_ERR_RANGE (-40)
struct fe_pd { uint32_t (*rd)(void *); void (*wr)(void *, uint32_t); void *ctx;
               void (*cfg)(void *, unsigned port, uint32_t mask, unsigned mode, unsigned pull); };   /* cfg only needed by fe_init */
#define FE_CAL_SIZE 0x90u
struct fe_state { uint32_t word; uint32_t dac_a, dac_b; uint8_t applied[2]; };   /* RAM 0x8009E2D8+8 and 0x8009E2BC/+4 */
void fe_cal_defaults(uint8_t *cal);                    /* stock default calibration arrays (0x80013010..0x80013058, S): offsets 990000, trim 0, gains 1000 */
int  fe_init(struct fe_state *f, const struct fe_pd *p);  /* 0x80012520: PD17-19 outputs, PD11/12 + PE11 inputs (pull-down), clear PD17-19, clear word bits 13 and 22, shift out */
int  fe_apply(struct fe_state *f, const struct fe_pd *p, const struct fpga_ops *o, const uint8_t *s, const uint8_t *cal, int ch);   /* 0x80008BA0 (ch 0) / 0x800095FC (ch 1) */
int  fe_reg1a_value(const uint8_t *s, const uint8_t *cal, uint32_t *v);   /* tail of 0x8001D71C chain: reg 0x1A */
void     fe_gain_flags(int32_t v, uint8_t *f1, uint8_t *f2, uint8_t *f3);          /* 0x800209CC (S): f1->sp+2, f2->sp+3, f3->sp+4 */
uint32_t fe_pack_a(uint32_t sh, uint32_t w0, uint32_t f3);                          /* 0x800125D0: w0 = coup|big<<8|f1<<16|f2<<24 */
uint32_t fe_pack_b(uint32_t sh, uint32_t w0, uint32_t f3);                          /* 0x80012624 */
uint32_t fe_set_b16(uint32_t sh, int s2_is_1);                                      /* 0x80012914: bit16 = (s[2]!=1) */
void     fe_shift_out(const struct fe_pd *p, uint32_t word);                        /* 0x80012934 */
uint32_t fe_channel_word(const uint8_t *s, int ch, uint32_t *f3);                   /* 0x80008BA0 / 0x800095FC argument build; ch 0=A 1=B */
int      fe_offset_value(const uint8_t *s, const uint8_t *cal, int ch, uint32_t *out);  /* 0x80008910 / 0x80009368 (before 0x8000F9BC) */
uint32_t fe_dac_word(uint32_t a, uint32_t b);                                       /* 0x8000F9BC: value for reg 0x13 */
#endif
