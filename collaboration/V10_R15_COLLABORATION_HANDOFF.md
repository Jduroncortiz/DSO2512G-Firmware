# V10-R15 collaboration handoff

Evidence-only summary; no third-party source copied, no licences assigned. J00 / skysurf repository not used.

## Likely common to V9 and V10 (algorithms)
* Voltage statistics engine (`0x80006AD4` here): per-code step vdiv/25, sum and sum of squares over n samples, gain per mille, 1010/970 divisors, clip markers, fdlibm sqrt scaling.
* TOP/BASE histogram search (5 % threshold) and edge-run period/duty/frequency (hysteresis span/8; ps and micro-Hz units).
* Key event format (code | 0x40 PE | 0x80 long), main-key rules (RUN/STOP, SINGLE s[0]=2), trigger fields s[0x40..0x43], position limit 8 divisions.
* Time per sample = tb*1000/G14 with G14 = samples/div x 1000.

## V10-specific (keep separate)
FPGA registers (0x16 decimation, 3 start, 2 flags), shift-word bits 13/14/15/17/22/23, calibration DAC path, settings image offsets, RAM addresses.

## Open questions for collaborators
Meaning of s[0x130] (key 9); probe attenuation use; AUTO setup `0x80008430`; zoom; FPGA decimation (plain vs min/max); roll ring fetch; bits 14/15/23.

## Reusable verification method
Unicorn executes the original routine with stubs; vectors under `v10_firmware/tests/vectors/`; native C compared bit-for-bit (`make hosttest-r15meas`, `-r15key`).
