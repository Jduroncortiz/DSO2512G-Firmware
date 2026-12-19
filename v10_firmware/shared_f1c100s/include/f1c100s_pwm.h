/* F1C100s PWM (processor level), reconstructed from the stock PWM library 0x80001BEC (init), 0x80001D14 (period), 0x80001C7C (duty). Tags S/R/H/I/U/HW per community_release/EVIDENCE_CLASSES.md (nothing here is HW).
 * Channel 1 (PWM1, PF5 alt 4): ctrl field (bits 15..) = 0x1F | en<<5 (| 1<<9 only when the requested frequency equals 24 MHz), enable bit 21 of PCCR;
 * period register (+0x08) = [31:16] (24e6/freq - 1), [15:0] duty counts = duty_percent * (24e6/freq) / 100, clamped to the period. Stock request: 10 kHz. */
#ifndef F1C100S_PWM_H
#define F1C100S_PWM_H
#include <stdint.h>
#define F1C_PWM_BASE 0x01C21000u
enum { F1C_PWM_OK = 0, F1C_PWM_RANGE = -1, F1C_PWM_TIMEOUT = -2 };
uint32_t f1c_pwm_duty_counts(uint32_t freq_hz, uint32_t percent);   /* 0 if freq==0 */
int f1c_pwm1_init(uint32_t freq_hz, uint32_t poll_budget);          /* programs PCCR + period; duty 0 */
int f1c_pwm1_set_percent(uint32_t freq_hz, uint32_t percent, uint32_t poll_budget);
#endif
