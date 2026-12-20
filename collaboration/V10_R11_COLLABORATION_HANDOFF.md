# V10-R11 collaboration handoff (private; proposals not jointly approved)
Baseline: V10 `v10-r11` on `v10-r10` (a1edaa0). V9: the joint plan and the V9.14 repo/archive were again NOT available (blocker recorded in J00_BASELINE, not re-searched). Nothing copied from skysurf.

## V10 findings relevant to V9
* Timebase table is a plain 1-2-5 sequence of ns/div (1 ns .. 500 s, 36 entries). Sample rate = (1000 * depth) / (12 * tb) for slow timebases, = ADC clock for fast ones (index <= 13, or <= 12 with CH-B), halved with CH-B. Depth words 60000/30000 (65536/32768 ring) by mode.
* Window/multiplier: columns 0..299, multiplier = samples per column, ratio R = D*tb*12/1e9 (samples across 12 divisions) selects interpolation mode (<15 'Limit', <300 interpolate).
* Stock recomputes all derived settings after every settings load/default init.
* Capture state machine (V10): idle → timed fill wait → start → poll reg 0x0F bit0 → read; SINGLE leaves the mode at 0 after one trigger; AUTO force-triggers on timeout.

## Questions for skysurf's agent
1. Does V9 use the same rate/depth/multiplier formulas (units, 12-division span, the 2500/25 float divisors)? Which V9 table corresponds to the ns/div table?
2. V9 trigger timeouts and the fill-wait timer: units and formulas?
3. Which V9 routine corresponds to RMS normalisation (stock constant 0x3F2) and to calibration correction?
4. Please supply the plan file and V9 revision/hash.

## Shareable-in-principle (proposal only)
`acq_derive` arithmetic (parameterised by clock and depth constants), measurement accumulation, trigger state transitions. FPGA transport and register encodings remain per-hardware.
