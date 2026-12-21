# V10-R19 collaboration handoff
No access to the joint plan or skysurf's repository was used; nothing copied. skysurf R02-R04 remain evidence only (no licence assigned). Credit: skysurf, H1BAN, Tim Schuerewegen, fpv191.

**Shared V9/V10 candidates** (same F1C100s, same stock structure): startup/vector/stack scheme (`start.S`), app header + image tool, CPU PLL sequence (`platform.c`), MMU table + attributes, watchdog policy, LRADC init/sampling/mapping (`power.c`), shutdown ordering (`lifecycle.c`), linker footprint assertions. Register sequences were Unicorn-compared against the **V10** stock body only; V9 addresses differ and must be re-traced (`tests/emu_diff_r19_platform.py` takes the body path as an argument).
**Keep separate:** board GPIO assignments (PE6/PE11/PD pins are V10 PCB-specific), FPGA registers/protocol.
**Questions for the V9 side:** is PE6 also the power hold on V9? Watchdog interval/feeder? Is the stock vector block layout identical? Does boot0 leave the MMU off?
**Need from anyone with hardware access (not requested here):** boot0 handover state, watchdog timeout, PE6 behaviour. No hardware was touched.
