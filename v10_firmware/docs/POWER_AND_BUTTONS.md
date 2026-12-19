# V10 power-management and button findings (static analysis of V2.0.5-III; nothing run on hardware)
Verified (S):
* Front panel 0x80012520: PD17-19 outputs (pull field 2), PD11/PD12 inputs, PE11 input (pull field 2), PD17-19 driven low.
* 0x80012934 shifts a 24-bit word into a serial chain: low byte first, MSB first, PD17 = data, PD19 = clock (rising edge), PD18 = latch pulse after 24 bits.
* 0x80012698 matrix scan: word |= 0xFF, one column bit cleared per step (8 steps), 10 us settle (0x8000A908(10)), then PD_DAT bit11 -> row 1, bit12 -> row 2; key code = row*8 - 8 + (step+2) -> 2..17. After a hit the low byte is cleared and re-shifted.
* 0x8000979C direct read: PD11 high -> 1, PD12 high -> 2. Mailbox: 0x8009E2D8.. (see key-path notes).
* PE6 (mask 0x40): init 0x8001A17C (output, pull 2, set high, arms a 1 s callback), writer 0x8001D6F4(v). Main init (0x800154D4-0x80015694) writes 0, then 1 after PWM1/PF5 init, ... later paths write 0 (0x800191E8, 0x80019254, 0x8001A2F8, 0x8001C400).
* PWM1 = PF5 alt 4 (10 kHz requested, duty 0 initially, duty setter 0x80015208), PWM0 = PE12 alt 4 (config 0x28A).
Not established (U): PE6's function (backlight enable? analog supply? power hold?) - NOT claimed to be the power latch; the PE11 input role (power key candidate, PE_DAT 0x01C208A0); what the remaining 16 bits of the shift chain drive; the controlled power-off sequence. Next: trace callers of the PE6 clears (0x8001A2F8, 0x8001C400) and the long-press/shutdown path from the key mailbox.
The V9 `pe6_write` naming correction (skysurf R02) does not apply to V10.

## Independent follow-up (source snapshot R4)
- Decompressing the stock initialized RW data (scatter destination 0x8009E094, 0x7C4 bytes) gives four zero bytes at 0x8009E2E0, the shift-chain shadow word. This is its startup value, not evidence that the upper 16 bits should remain zero during operation. Other stock routines modify them. The driver now initializes its shadow to zero, checks the direct row state before scanning and restores the low byte to zero even when no key is found, consistent with 0x80012698–0x80012760. It also restores that idle byte on a timer error. Standalone bring-up does NOT enable the panel scanner.
- PE11 is sampled by 0x800097C0; panel_service (0x80012828 onward) adds 0x40 to mailbox key codes when it is high. This verifies a modifier role in that path, not physical POWER button identity or shutdown polarity.
- Timer waits now return status. LCD initialization aborts on a timer error, and the standalone target parks instead of sending further LCD initialization commands. A poll budget is not a calibrated wall-clock timeout.
