/* V10-R23: PE11 key state machine, stock 0x8001A1E4 (the routine R14-R22 labelled "front-end settling 0x8001A1F0"; it is NOT a settling mechanism: it polls PE11 every tick of the 15 ms
 * timer 0x80182904 and produces the key-mailbox events 1 (short press) and 0x81 (long press), RAM 0x8009E2D8 +3 state, +4 counter, +5 event). Evidence: S (full disassembly), R (this
 * file), H (Unicorn differential, tests/emu_diff_r23_pwrkey.py). The stock long-press branch also runs the power-off sequence (0x8001B708/0x8001D6F4/0x80015208): the native application
 * NEVER executes it (physical shutdown stays disabled); `shutdown_seq` is reported only so that the evidence is complete. Not wired to hardware: PE11 polarity/beeper are unvalidated. */
#ifndef PWRKEY_H
#define PWRKEY_H
#include <stdint.h>
struct pk_state { uint8_t state, cnt, event; };                 /* 0x8009E2D8 + 3, +4, +5 */
struct pk_in { uint8_t tick, pe11_a, pe11_b, other_key; uint8_t s134; };   /* tick: timer expired; pe11_a: first PE11 read; pe11_b unused; other_key: kp_scan result != 0 (read after PE11 in state 1) */
struct pk_out { uint8_t beep, shutdown_seq, ext_call; };        /* beep: 0x32 short / 0x50 long (0x80005F00 argument); shutdown_seq: stock long-press power-off sequence would start; ext_call bit0: 0x8001B708(0x2B0000) taken */
void pk_step(struct pk_state *st, const struct pk_in *in, struct pk_out *out);
#endif
