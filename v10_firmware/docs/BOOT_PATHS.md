# Boot paths: stock boot0 vs FEL (V10 minimal firmware)
| item | launched by stock boot0 (flash) | launched through FEL (BROM USB) |
|---|---|---|
| entry | boot0 copies `hdr[0x10]-0x20` bytes from flash slot+0x20 to 0x80000000 and jumps there (S, boot0 0x1D4-0x36C, no size cap/checksum). Image needs the 32-byte `.EXE ... EXEC` header in flash. | host uploads to SRAM (0x0..) or DRAM and runs it; no header, no boot0 |
| DRAM | initialised by boot0 (param block fn 0xD7C: base 0x80000000, size 32 MB) (S) | NOT initialised: DRAM init needed first (xBoot `sys-dram.c`, MIT) or run only from the 32 KiB BROM-visible SRAM (U: size to confirm) |
| clocks | boot0 state; whether it also sets CPU PLL is U; the stock app re-inits clocks itself | BROM default (24 MHz OSC): `f1c_delay_*` still valid (timer1 uses OSC24M) |
| stack | own stack in image RAM (`__stack_top` in the linker script) | same |
| MMU/caches | boot0 leaves caches enabled/disabled: U (stock app sets up its own MMU at 0x8001D5DC) - the bring-up target touches neither | BROM state: off |
| peripherals | PD/PE/PF pins and timer1 are programmed by the target itself (stock does the same) | same |
Status: only the boot0 path is targeted today (`targets/lcd_bringup`). A FEL variant needs a DRAM-init SPL; not started. Nothing here has run on hardware.
