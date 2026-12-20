# V10-R12 collaboration handoff (private; proposals only; plan and V9 repo still unavailable - not searched again)
## V10 findings potentially useful for V9 (hardware-specific parts marked)
* **Software timers**: object {start, 3*units}; free-running 3 MHz DOWN counter; expired when (start-now) >= ticks, and the check restarts the timer; arithmetic is wrap-safe. Portable.
* **Capture state machine** (portable logic, V10 register numbers): STOP/RUN/SINGLE in s[0]; sweep s[0x41]; states idle -> fill timer (2e6 or 1.2e6 x depth / sample rate in us) -> start -> poll trigger bit -> complete; timeout 5 ms / 200 ms / 500 ms (signal present); forced trigger only when s[0x41]==0 and not SINGLE; SINGLE returns to STOP after one trigger; reg2 bit7 toggles per capture; roll state for long timebases (s[0xED]) with 50/60 ms steps.
* **Signal-present test**: max-min > 25 codes from a min/max register, optionally trigger level inside the span.
* **Front end (V10-specific)**: 24-bit shift chain on PD17-19 shared with panel scan; vertical offset DAC reg 0x13 (2 x 12 bit; offset(uV)*4096/3.3e6, default 990000 + scaled offset, gain trim /1000). V9 may differ.
## Questions for skysurf's agent
1. Do V9 timers/state machine use the same fill-time formula and timeout constants? 2. Is there a V9 equivalent of reg 0x13/0x1A and of the signal-present test? 3. RMS normalisation constant (0x3F2) equivalent? 4. Please supply the joint plan and V9 revision.
No third-party source was copied.
