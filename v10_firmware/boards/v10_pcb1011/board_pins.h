/* DSO2512G PCB V10.1.1-III board definitions (all from V2.0.5-III ARM instructions; V = verified in disassembly, U = role not established).
 * LCD pin map independently contrasted with skysurf's V9.x map (DSO_V914_offline_R02): V9.x uses PD1-8/PD18/PD19/PD21 (mask 0x2C01FE) - NOT used here. */
#ifndef BOARD_PINS_V10_H
#define BOARD_PINS_V10_H
#include "f1c100s_pio.h"
/* LCD, GPIO-bit-banged 8-bit bus on port D (S: 0x8000198C, 0x80015220, 0x80015250) */
#define V10_LCD_PORT       F1C_PORT_D
#define V10_LCD_DATA_MASK  0x0FFu          /* PD0-PD7 */
#define V10_LCD_WR         0x100u          /* PD8  */
#define V10_LCD_RS         0x200u          /* PD9  (0 = command, 1 = data) */
#define V10_LCD_CS         0x400u          /* PD10 */
#define V10_LCD_GPIO_MASK  0x7FFu
/* PWM outputs (S: 0x8001AC40, 0x8001ABE8): PF5 = PWM1 alt 4, 10 kHz requested, duty setter 0x80015208 (probable backlight, U);
 *                                          PE12 = PWM0 alt 4, config word 0x28A, role unverified. */
#define V10_PWM1_PORT F1C_PORT_F
#define V10_PWM1_MASK 0x20u
#define V10_PWM0_PORT F1C_PORT_E
#define V10_PWM0_MASK 0x1000u
/* PE6 (mask 0x40): output, pull field 2; init 0x8001A17C sets it high, writer 0x8001D6F4(v). Main init (0x800154D4-0x80015694) drives
 * it 1,0,1(after PWM1 init),... ROLE UNESTABLISHED - not asserted to be the power latch. */
#define V10_PE6_PORT  F1C_PORT_E
#define V10_PE6_MASK  0x40u
/* Front panel (S: init 0x80012520, scan 0x80012698/0x80012934, direct read 0x8000979C) */
#define V10_PANEL_OUT_MASK 0xE0000u        /* PD17..PD19 outputs: serial shift chain */
#define V10_PANEL_DATA     0x20000u        /* PD17 = serial data */
#define V10_PANEL_LATCH    0x40000u        /* PD18 = strobe after 24 bits */
#define V10_PANEL_CLK      0x80000u        /* PD19 = shift clock (rising edge) */
#define V10_PANEL_IN_MASK  0x1800u         /* PD11, PD12 inputs, pull field 2 */
#define V10_PANEL_PE11     0x800u          /* PE11 input, pull field 2 (read via PE_DAT 0x01C208A0; role U: probable power key) */
#endif
