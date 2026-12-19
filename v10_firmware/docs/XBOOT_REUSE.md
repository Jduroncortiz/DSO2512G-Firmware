# XBoot (xboot/xboot, MIT, (c) 2007-2023 Jianjun Jiang) - reusable processor-level components
Repository LICENSE: MIT. Per-file notices checked from the raw files (header text present = MIT notice with the same copyright):
| file | notice in file | intended use | status |
|---|---|---|---|
| mach-f1c100s/start.S | MIT | reference for reset/stack/relocation for the FEL variant | not copied |
| mach-f1c100s/sys-dram.c | MIT | DRAM init for the FEL path (boot0 already does it for the flash path) | not copied; needed only for FEL |
| mach-f1c100s/sys-uart.c, driver/uart-16550.c | MIT | UART0 driver (pins/clock still to be taken from boot0 evidence) | not copied |
| driver/gpio-f1c100s.c, clk-f1c100s-pll.c | MIT | cross-check of PIO/PLL register use; our `f1c100s_pio.c` is independent and matches the stock `gpio_config` | cross-check only |
| include/f1c100s/reg-ccu.h, reg-tcon.h, reg-debe.h, reg-dram.h | NO per-file notice (only repository MIT) | register maps | treat as MIT via repository; keep the LICENSE text with any copy |
Other repositories: nminaylov/F1C100s_projects is GPL-3.0 (reference only, would make a combined work GPL); minilogic/f1c_nonos declares no licence (no reuse without the author's permission).
Rule used: reuse an MIT file verbatim (keeping its notice) only when the stock firmware does not already give instruction-level evidence of the same operation; the V10 LCD is not driven by the F1C100s TCON/DEBE at all (GPIO bit-bang), so those headers are irrelevant for the LCD.
