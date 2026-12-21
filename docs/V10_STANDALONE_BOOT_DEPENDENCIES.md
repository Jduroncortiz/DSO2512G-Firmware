# V10 standalone boot dependency matrix (R19, supersedes the R18 inventory)
Classes: **native** (reconstructed here, host-tested), **inherited** (relies on boot0/stock state), **partial**, **unresolved**. Evidence tags as in `V10_BOOT_AND_MEMORY_LAYOUT.md`. Nothing is hardware validated.

| Subsystem | Class | What the native app does | Stock evidence | Remaining |
|---|---|---|---|---|
| Boot0 / BROM / DRAM init | inherited (Strategy A) | assumes DRAM ready, body at `0x80000000`, SVC mode | header + loader behaviour from docs (S/I) | Strategy B: DRAM parameters (U), licensed references unreviewed |
| Processor startup | native | modes, stacks, BSS, vectors, bounded failure | `0x80000000` startup (S) | stack depth measurement (U) |
| Clock controller (CPU PLL 408 MHz) | native | stock-equal write sequence + lock wait (bounded) | `0x80003254` Unicorn (S, H) | bus/peripheral gates beyond this: inherited; register meanings A |
| MMU / caches | native | identical table to stock, own enable | `0x8001D5DC` Unicorn hash (S, H) | enable path not Unicorn-run (CP15 stubs), no hardware proof |
| Interrupt controller | native (unused) | IRQ/FIQ masked, nothing enabled | stock uses ISRs (USB/timer) | none needed while polled |
| Watchdog | native | restart key at entry, enable after FPGA init, health-gated feed | `0x800047C4/0x800047F8` Unicorn (S, H) | timeout seconds (U); stock 2 s feeder not re-traced |
| Power latch PE6 | partial | assert high, ordering deviation, release opt-in | `0x8001A17C`, `0x8001D6F4`, tails (S) | role U; low pulse unexplained |
| LRADC | native | stock init + read + validity gating | `0x80014BC0`, `0x80014BAC` Unicorn (S, H) | clock gate inherited (U); `s[0x141]` path |
| GPIO | native | `f1c_pio_*`; only documented pins | stock pin tables (S) | unidentified pins untouched |
| Timer 1 | native | 3 MHz down counter | `0x8001D970` (S) | - |
| UART2 | native | 115200 at 408 MHz | `0x80003448` (S) | - |
| LCD + backlight PWM | native (R12/R13) | init + panel writes, PWM1 50 % | stock sequences (S) | stock-derived init table is local-only |
| Keypad | native | shift chain + rows (R14/R15) | S | key 9 / power key U |
| SPI0 flash | native, read-only | reads only | S | never written |
| SPI1 FPGA | native | link test before acquisition | S | FPGA registers beyond stock-known stay untouched |
| USB MUSB | native (R16) | polled CDC | S/I | VID/PID is ST's (not ours); clock/PHY gating inherited (U) |
| Shutdown lifecycle | partial | ordered, gated, opt-in latch | S tails | manual/power key (U); not executed |

**Strategy A dependency list:** intact boot0 + lock block, DRAM init, header format (verified), <=0x140000 B, entry `0x80000000`, PE6/clock/PLL state tolerant, 4 KiB SVC stack. **Strategy B additional:** BROM-format boot0, DRAM init, SPI loader, handoff; licence/provenance review of any reference implementation before reading it for reuse (not started). Remaining risks: PE6 role, watchdog timeout, unknown boot0 handover, no on-hardware evidence.

## R20 update
Handover contract from boot0 analysis (see `V10_BOOT_AND_MEMORY_LAYOUT.md` R20 addendum): watchdog already armed (0xB), SVC mode with IRQ/FIQ masked, MMU/caches off, DRAM and clocks initialised, SPI0 initialised. Unverified on hardware: BROM state, CPU clock at entry, PE6 level at entry. The image header must not carry `eGON.EXE` at bytes 4..11.
