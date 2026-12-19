# Firmware reconstruction: maps, findings, unknowns

**NOT PHYSICALLY VALIDATED.** Tags as in `history/EVIDENCE_CLASSES.md`.

## Maps (machine-readable)
| File | Content |
|---|---|
| `reconstructed_firmware/maps/v10_function_register.json` | Function register for V2.0.5-III: address, purpose, V9 correspondence, source file, status. **No entry is hardware-validated.** |
| `reconstructed_firmware/maps/symbols_v205.json`, `seed_v205.json` | Annotated stock function addresses with calling convention, evidence and confidence; input to `reconstructed_firmware/tools/gen_symbol_map.py` and `arm_build/ld/v205_symbols.ld` |
| `arm_build/ld/*.ld` | Linker scripts: `gen3_ext.ld` (extension region with overlap ASSERTs), `v205_symbols.ld` (stock symbols), `ld/` holds only the Track B scripts |

Key stock addresses used by the extension: `take_key_event` 0x80010DD0 (leaf, mailbox byte at 0x8009E2DD); `key_scan_primary` 0x80012764; `usb_set_mode` 0x8001FE88; USB screen 0x8001FD7C (loop 0x8001FDF0–0x8001FE10); ISR 0x800204A8; `usb_ep_write` 0x80020040; acquisition worker 0x8001747C; sample reader 0x8000F7DC; `spi1_init` 0x8001CA38; FPGA read/write 0x800153F4/0x80015468; LCD init 0x80014EEC.

## Memory map (S)
* Application image copied to 0x80000000 by boot0; RW copy/decompress/zero per scatter table (`HARDWARE_ARCHITECTURE.md`); ZI ends 0x812088B0.
* Stacks (und/abt/irq/fiq/svc/sys): 0x81FB5000, 0x81FC1800, 0x81FDA800, 0x81FE7000, 0x81FF3800, 0x82000000.
* Extension: 0x81209000–0x81211000 (code+rodata ≈ 7.2 KB, bss ≈ 13 KB), C-library heap base moved to 0x81211000 (literal at 0x80005350). 0x81000000–0x81000048 is read by the application (**U** what) and deliberately avoided.
* MMU table 0x800A0000 (inside ZI).

## Linker / scatter-loading
The stock scatter table is relocated into the appended area: new first entry copies the extension with the *original* copy handler (0x80000124), an extra entry zeroes the extension bss, and the three original entries follow; the two relative words at 0x800000C0/0x800000C4 point to the new table. `patcher/check_scatter_layout.py` verifies RW/ZI are identical to stock after startup and that the extension survives. Body growth: 16 edits, payload 7,296 B appended at body offset 0x9F000 (`manifests/r8_1/gen3_v205III.manifest.json`).

## Algorithms reconstructed (R, H)
Acquisition plan and ring arithmetic (`acq_plan.c`); SPI1 frames and burst read (`f1c100s_spi.c`, `fpga_sample.c`); LCD init sequence (81 events, extracted by `v10_firmware/tools/extract_lcd_init.py` from the stock instructions and generated **locally** — the table is stock-derived and not distributed; see `v10_firmware/stock_derived/README.md`); PWM backlight (24 MHz source, 10 kHz: period 2400, duty = percent × 24); UART divisor; panel scan (8-step matrix, 10 µs settle); stock soft-float helper semantics.

## Identified stock functions
See the register file; plus: `rw_decompress` (scatter entry 1, handler 0x800000C8; format documented in the header of `tools/rw_decompress.py`), FAT bring-up 0x80001168, record export 0x8000158C, MSC geometry 0x80001B68, framebuffer present 0x8001165C.

## Remaining unknowns
Statistics routines and the 300-point path; sinc interpolation tables' role vs raw export; FPGA registers 0x05/0x07/0x13/0x16 meaning; ADC mapping; power-latch path (PE6) and PE11 role; shift-chain upper bits; GC9306 "A4 parameter count" discrepancy in the 81-event LCD init; tail 150 KB blob; header field +0x0C; what lives at 0x81000000; UART2 TX pin; real USB host behaviour.

## Stock legacy findings kept for reference (older hardware)
The Gen-III command set was developed independently and deliberately omits unrestricted memory/flash/FPGA read/write commands. Cross-version alignment of V1.3.0C ↔ V9B4 was used to *locate* equivalent code in V2.0.5; every address in `gen3_pcb1011/binding.h` was re-read in the V2.0.5 binary.
