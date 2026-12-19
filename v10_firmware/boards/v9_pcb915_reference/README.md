# V9.x (PCB915) LCD pin map - reference only, NOT a build target
Source: skysurf, DSO_V914_offline_R02 (offline analysis of H1BAN's V1.3.0C PCB915 decompilation and stock fw.bin). skysurf's R02 states
third-party licensing "must be clarified before public integration": no code from R02 is copied here, only facts (pin numbers, init values) that
we re-derived independently from the V2.0.5-III instructions.
V9.x: PD1-PD8 data, PD18 WR, PD19 RS, PD21 CS, GPIO mask 0x2C01FE. V10: PD0-PD7 data, PD8 WR, PD9 RS, PD10 CS, mask 0x7FF (see boards/v10_pcb1011).
The V9 *waveform* (order of WR/RS/CS edges) has not been verified by us; a backend would need the same instruction-level check before use.
The V9 `pe6_write` naming correction (real mask 0x400 = PE10) does NOT apply to V10, where the function genuinely drives PE6 (mask 0x40, verified at 0x8001D6F4).
