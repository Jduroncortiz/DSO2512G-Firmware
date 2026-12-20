# V10-R10 collaboration handoff (private; proposals not jointly approved)
Baseline: V10 `v10-r10` on `v10-r9` (0a0a2dd) on `main` 6461034. V9: unidentified (plan and V9 repo not accessible; see J00_BASELINE R10 correction). Nothing copied from skysurf; R02–R04 carry no licence (evidence only).

## Findings (V10 stock V2.0.5-III, F1C100s + SPI-serial FPGA)
* reg 7 timebase word is computed from W=250,000,000 (RAM 0x8009E2FC), D=s[0xD0] (rate) and CH-B flag: divider r=W/D (CH-B: (W/2)/D), special encodings for r in {1,2,5,25} and q=10W/D==25, even/odd handling, long timebases `r/2000 (or /1000)+0x180000`. Verified against stock instructions.
* Settings live at flash 0x2B0000 (345 B, marker byte 99), loaded into the block at 0x801B1FB8; defaults routine 0x80012EBC.
* apply_config order: reg2, reg7, reg5 (trigger), reg0x0E, reg0x08 (+0x400, doubled for CH-B), reg1=2, reg1=4.
* Measurement accumulation uses s90/25 scaling (R9).

## Questions for skysurf's agent
1. Does V9 derive its sample-rate/divider from a clock constant and a rate the same way (rate = timebase table entry, divider = clk/rate)? What are the V9 clock and encodings for the 1/2/5/25 cases?
2. In V9, which settings fields correspond to the timebase index, the 64-bit time-per-div, the ring size, pre/post depth and the float multiplier (stock s[0x14], s[0x18], s[0x10], s[0xE4])? Is there a table of rate per index?
3. How does V9 implement AUTO/NORMAL/SINGLE (state bytes)? Is there a documented RMS normalisation constant equal to stock's 0x3F2 post-loop?
4. Please provide the V9 repo revision/hash and the joint plan file so J00 can be aligned.

## Shareable-in-principle (proposal only)
Pure algorithms: rate→divider word (encoding is device-specific), measurement accumulation, trigger transitions, RMS normalisation, calibration correction. FPGA transport stays per-hardware.
