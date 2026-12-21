# V10 standalone boot dependency inventory (for R19)
Evidence: stock body (648,160 B, SHA-256 `34ea72ac...6be9a`) and its 32-byte header (`EXE`, type 3, size 0x9E400, `EXEC`). No full-flash image is produced; no boot binary is modified.
| Item | Stock evidence | Native status |
|---|---|---|
| Image header / load | header `EXE` + size, body loaded at `0x80000000` by an earlier boot stage (not in the body) | native links at `0x80000000` (RAM 256 KiB); no header generated (`v10_app.bin` is raw) |
| Entry / startup `0x80000000` | sets SP for UND `0x81FB5000`, ABT `0x81FC1800`, IRQ `0x81FDA800`, FIQ `0x81FE7000`, SYS `0x82000000`, SVC `0x81FF3800`; clears SCTLR V bit; copies a vector block (`0x80000C90`) to 0 (or `0xFFFF0000`) ; then relocation/BSS code | native `start.S` sets only its own stack (top of 256 KiB, 4 KiB); no vectors, no IRQ, no MMU/cache setup: relies on the boot state (UNVERIFIED) |
| RAM range | stock uses RAM up to `0x82000000` (32 MiB DRAM); stock RW image at `0x8009E094` (decompressed) | native uses the first 256 KiB only; DRAM controller is assumed initialised by boot0 |
| Compression | stock RW data is compressed (decompressed image used for analysis) | not needed: native is uncompressed |
| Clock / PLL | stock `0x80003F90`, `0x800207D8` (CCU) and timer-1 init `0x8001D970` | native programs timer 1 only; CPU clock assumed 408 MHz (`STOCK_CPU_HZ`) from boot0 |
| Watchdog | stock enables (`0x800047C4`) and feeds (`0x800047F8`) the F1C100s watchdog | native does not enable or feed: if the boot stage leaves it armed the app resets (R19 must decide; native must not disable it unauthorised) |
| Power latch PE6 | set high by `0x8001A17C` early | native never touches PE6 (boot0 state assumed to hold power) |
| LRADC | stock init `0x80014BC0` | native only reads (no init) |
| Exceptions | stock vector table copied; handlers include a USB/timer ISR | native polled, no handlers installed |
| Flash partitions | settings `0x2B0000`, images `0x2F2000/0x2F3000..`; calibration region per R13 | native SPI0 is read-only; no layout beyond these is claimed |
Open for R19: boot0 handover state (MMU, caches, watchdog, PE6, SPI/FPGA state), header format for an app slot, vector/IRQ needs, whether `lcd`/PWM/FPGA init can rely on stock state. No hardware execution is authorized.
