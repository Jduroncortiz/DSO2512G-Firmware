# Hardware and architecture (PCB V10.1.1-III)

**NOT PHYSICALLY VALIDATED.** Tags: S stock binary, R reconstructed, I inference, U unknown, C community/photo evidence (not verified by us). Nothing here was measured by the project except operator-reported flash identification and supply voltage (historical operator evidence, not independently verified).

## Identification and revision differences
| Item | Value | Tag |
|---|---|---|
| Board / firmware | PCB V10.1.1-III, stock V2.0.5-III, hardware id byte 3 ("Generation III") | operator/S |
| SoC | Allwinner F1C100s, ARM926EJ-S (ARMv5TE, ARM state in stock code), 32 MB SDRAM at 0x80000000 | S |
| SPI flash | Winbond W25Q32JV 4 MiB; ID reads reported: 9F=EF4016, 90=EF15, AB=15, 15=6060 | operator |
| Earlier boards | V9.x (V9.14/9.15, stock V1.3.0C, hw id 2) differ in GPIO roles (e.g. V9 shift chain PD9/10/11 vs V10 PD17/18/19), SPI1 read endianness (V9 little-endian vs V10 big-endian per skysurf R11), and code layout | S/C |
| V9.14 board photo review (not V10) | F1C100s, PUYA P25Q32SH flash, JWT 25 MHz, SM74HC595D, 74HC4051, dual MXT2088 8-bit ADC and AGM AG1KLPQ48 FPGA (**C**, unmarked/external reports) | C |
V10 component population is **not** assumed equal to V9.14.

## Peripherals used by stock V2.0.5-III (S unless noted)
| Function | Detail |
|---|---|
| Console UART | UART2, PD13/PD14 function 3, `uart_init(2, 408000000, 115200)`; actual divisor 55 → ≈115,909 baud if UART clock = CPU/4 (**I**); which pin is TX **U** |
| FPGA upload UART | UART0 PE0/PE1, 230,400 8E1, used only if lock[9]==0x28 ("Upload FPGA firmware") |
| FPGA link | SPI1 @0x01C06000, pins PE7–PE10 function 4, divider 9 |
| Flash | SPI0, divider 3; boot0 and application both use it |
| LCD | 320×240 RGB565 framebuffer at 0x80183110 (V10); controller driven by **GPIO bit-bang**, not TCON/DEBE; init sequence 81 events (0x80014EEC); part number **U** (GC9306 suggested, **C**) |
| Backlight | PWM1 on PF5, 10 kHz, 50 % set right after PE6 goes high (role **I**) |
| Keys | LRADC and a matrix: 24-bit shift chain (PD17 data, PD19 clock, PD18 latch), rows PD11/PD12, key codes 1..17; PE11 modifier (adds 0x40) |
| Power | PE6 output (held high in normal operation); role **U** (not proven to be the power latch); controlled power-off path **U** |
| USB | MUSB-like block at 0x01C13000, IRQ 26 (see `USB_ARCHITECTURE.md`) |
| Watchdog | Started by the application (code 0xB), fed by a 2 s software timer; timeout not verified (**U**) |
| MMU/caches | Enabled late in stock startup (0x8001D5DC): L1 table at 0x800A0000, SDRAM write-through cacheable |

## Boot process (S)
1. BROM loads boot0 (`eGON.BT0`, 0x3000 bytes at flash 0). BROM checksum: sum32 of LE words with word 3 replaced by 0x5F0A6C39 (stored value matches).
2. boot0 sets up DRAM (32 MB), reads the 32-byte header at 0x30000. If it reads `eGON.EXE` (factory-fresh) it provisions the lock block (below) from the flash's 64-bit unique ID.
3. boot0 **always** checks lock[0..7] == UID XOR "Dso_seed"; mismatch → LCD filled 0xFFE0 and hang. Hence flash contents are bound to the flash chip.
4. If lock[8]==0x5D it loads from the secondary slot 0x170000, else from 0x30000; copies (size−0x20) bytes from header+0x20 to 0x80000000 and jumps. **No checksum, signature or decryption of the application.** A call at 0x270C may clear lock[8] (input combination **U**).
5. Application start (`firmware_main` 0x800154C0): clocks → UART2 banner ("Wellcome to dso1511e...") → SPI0 → read lock block → optional FPGA upload → SPI1/FPGA init → watchdog → keys/LCD → calibration + sysParm + record load → FPGA self-test (write 0x11 = 0x123456, read back, print "TEST WAVE_DUTY_CTRL= %x"; the value is **not compared**) → main loop.

Scatter loading (S): the app's table at 0x800000C0+W entries {src,dst,size,func}: copy 0x8009E094→0x8009E858 (0x2BC), decompress → 0x8009E094..0x8009E858 (0x7C4), zero 0x8009E858..0x812088B0. Anything in the image tail after 0x8009E3E0 is overwritten/zeroed at startup, so extensions cannot run in place (see `history/PLACEMENT_STATUS.md`).

## Primary / secondary application slots
Primary slot 0x30000; secondary slot 0x170000 selected by lock[8]==0x5D (written by the stock udisk updater, which writes the received file contiguously from 0x170000 in 4 KiB steps then sets lock[8]=0x5D). Same header format, same lack of checks. **This project does not rely on the secondary slot, selector clearing or FEL for recovery**; the extension builder refuses images that would select it (`docs/history/SECONDARY_SLOT_ANALYSIS.md`).

## Settings and calibration regions
See `FLASH_LAYOUT.md`: sysParm 0x2B0000 (0x159 B, marker 0x63; settings struct base in RAM 0x801B1FB8, 0x158 B), calibration 0x2B1000 (0x8E B), record 0x2F2000 (0x208 B), 2 KiB tables from 0x2F3000 to 0x2FC7FF.

## Known unknowns
Power latch and shutdown sequence; shift-chain upper 16 bits (probable analog control: relays, multiplexers — **C**); FPGA identity (no ID/version register check found); UART2 pin roles; FEL path (needs DRAM init); LCD controller identity.
