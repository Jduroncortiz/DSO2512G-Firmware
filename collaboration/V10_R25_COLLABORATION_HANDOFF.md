# V10-R25 consolidated handoff for skysurf (shared F1C100s work)
Local, unpublished; nothing hardware validated. No third-party code and no stock-derived tables are included or referenced by content; algorithms were reconstructed independently and tested against locally derived vectors. Credit: skysurf, H1BAN, Tim Schuerewegen, fpv191. No licence is assigned on anyone's behalf. Do not copy this into other repositories without checking licences.

## Common (candidate for sharing across F1C100s scopes) vs V10-specific
| Area | Common algorithm / contract | V10-specific |
|---|---|---|
| Boot | boot0 loads the 32-byte `.EXE` header at flash `0x30000`, copies body to `0x80000000`, `blx`; SVC mode, IRQ/FIQ masked, DRAM/clocks/SPI0 up; `eGON.EXE` in the header triggers lock programming — never emit it; linker/TTB layout, stack split, watchdog handover (boot0 feeds, arms interval 0xB) | PE6 sequence (meaning unverified), lock block `0x00F000`, flash map for settings/cal/records |
| Platform | clock/PLL init, 1 MiB section MMU table, cache invalidate order, timer1 3 MHz, UART2 diagnostics, LRADC battery read, watchdog policy (feed ≈1 s, 5-retry budget), read-only SPI0 NOR (`0x03`) | FPGA SPI1 framing and register map, LCD init sequence (stock-derived, not shared) |
| Acquisition | transaction-based settings apply with RAM restore (not hardware rollback), epoch-based validity, display-only vs acquisition-requiring changes, retained-capture ownership | FPGA ring read-out, relay/range registers |
| Roll / AUTO / fast-interp / zoom | plan arithmetic (roll plan, AUTO stage engine, resample driver, zoom window math: half-width = tab[ztb]*150/D, centre = 150 + off/1000*25/D) | table B coefficients (local only), item masks |
| Measurements | stock-equivalent engines (R14/R15) on column arrays | nominal volts/ADC referencing |
| Saved records | slot format (0x800 slots, 0x68-byte blocks, no checksum), read-only parser | flash addresses `0x2F2000/0x2F3000` |
| USB | own CDC protocol, `docs/V10_NATIVE_PROTOCOL.md` | VID/PID 0x0483:0x5740 is ST's; unresolved |
## Remaining uncertainties
PE6 meaning; watchdog seconds; BROM entry state; relay/gain settling; STOP-time ring read; freq-counter units; calibration accuracy; zoom pan keys; saved-record key dispatch; key 9 / `s[0x130]`; generator state across faults.
Evidence and procedures: `docs/V10_R25_REPORT.md`, `docs/V10_NATIVE_EVALUATION_PLAN.md`, `docs/V10_BOOT_AND_MEMORY_LAYOUT.md`.
