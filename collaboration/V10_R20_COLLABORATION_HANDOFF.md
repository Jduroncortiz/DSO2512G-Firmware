# V10-R20 collaboration handoff
No third-party code used; no private repository consulted. Shared V9/V10 findings (addresses are stock body addresses, load 0x80000000):
- Zoom key `0x8002239C` (key 0x8D) and AUTO timebase stage `0x80008430`: logic in `v10_firmware/shared_f1c100s/src/zoom_auto.c` (own implementation, Unicorn-checked).
- `0x8001331C/0x8001C42C` are the fast-timebase interpolation buffer producer, not ring reads. Roll worker `0x8001747C`, ring start `s[0x44]-s[0x30]`, `s[0xEF]==1` uses display record `0x801B25C0`.
- boot0 (donor region, hashes only): watchdog interval 0xB armed and fed before `blx 0x80000000`; header +4..+11 == `eGON.EXE` is a special path; no checksum/compression; MMU/caches untouched.
- PE6 sequence high-low-high around timer1/UART2/SPI0/PWM init; electrical role unknown.
Open items to coordinate: AUTO states 0/1/3 and FPGA regs 0x12/0x14/0x18/0x19; zoom second view; roll worker path; saved-image records; front-end shift bits 14/15/17/23.
Licensing: skysurf material carries no licence and is evidence only; no licences assigned on others' behalf.
