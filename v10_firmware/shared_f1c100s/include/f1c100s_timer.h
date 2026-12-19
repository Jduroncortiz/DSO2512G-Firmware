/* F1C100s timer 1 used as a free-running delay counter. Register values are those written by the stock init at 0x8001D970 (S):
 * INTV=0xFFFFFFFF, CTRL=0x34 (prescale field 3, OSC24M source => 3 MHz), 0x36 (reload, wait until bit1 clears), then |=1. CUR (+8) counts DOWN. */
#ifndef F1C100S_TIMER_H
#define F1C100S_TIMER_H
#include <stdint.h>
#define F1C_TMR1_BASE 0x01C20C20u
/* Poll budgets are finite software limits, not calibrated wall-clock timeouts. */
enum { F1C_TIMER_OK = 0, F1C_TIMER_TIMEOUT = -1, F1C_TIMER_RANGE = -2 };
int      f1c_timer1_init(void);
uint32_t f1c_timer1_cur(void);
int      f1c_delay_ms(uint32_t ms);       /* ms*3000 ticks of 3 MHz, as the stock delay_ms 0x8000A8DC */
int      f1c_delay_us(uint32_t us);       /* us*3 ticks, as stock 0x8000A908 (S) */
#endif
