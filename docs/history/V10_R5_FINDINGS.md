# V10 R5 findings (offline; nothing executed on hardware; nothing physically validated)

Evidence classes: **V** verified in stock disassembly · **I** inferred · **C** candidate from community/photo evidence · **U** unknown. "Compiled" and "host-tested" never mean "works on the instrument".

## 1. Baseline
* R4/R4.1 source-review snapshot integrated over the working tree (22 files replaced, originals saved under `_backup_pre_R4_1/`; SHA256SUMS of the archive verified; gen3 sources were already identical). Rebuilt with GCC 14.2.1-1.1: both host suites pass.
* **Donor image `BKupOG_2512G-v2.0.5-III_ v10.1.1-III.bin` (expected SHA-256 aeed0bd0…7172a) is NOT present in the connected folders**, so `tools/verify_stock_baseline.py` could not be run. The pinned application-body hash (34ea72ac…6be9a) was checked against our R1 candidate and matches; the Operator-reported zero-difference comparison is recorded but not independently reproduced here.
* Not found in the mounted folders: `DSO2512G_V10_R4_local_update.zip`, `DSO_V914_offline_R12.zip` (and R05–R11), the three PC applications (only `DSO2512G-Flash-Tool-v1.1.zip` and an older `DSO2512G-Flash-Tool.zip` exist under "150 - Scope and signal generator…/Tools").

## 2. V10 SPI1 FPGA transport (all V unless noted)
| Item | Value |
|---|---|
| Pins | PE7-PE10 (mask 0x780), alternate function 4 (0x8001CA48). Pull argument at the call site is an uninitialised register (U) |
| Controller | SPI1 base 0x01C06000; CCU gate 0x01C20060 bit21, reset 0x01C202C0 bit21; GCR 0x80000003; TCR 0x44 (software SS, SPOL) mode 0; FCR 0x80008000; CCR = 9 \| 0x1000 (SPI0 flash uses cdr2 3) |
| Clock | divider 9 from an AHB/APB clock whose frequency boot0 sets (I: not measured) |
| Write frame | `[reg&0x7F][val BE32]`, 5 bytes, one CS frame (0x80015468) |
| Read frame | `[reg\|0x80]` then 4 bytes, **big-endian** (0x800153F4). V9 reads are little-endian per skysurf R11 — not interchangeable |
| Burst | `0x8A` (= register 0x0A \|0x80), CS held, N bytes, CS released by 0x800153B4 |
| FIFO | 64 bytes; stock waits for RX count unbounded — our driver bounds every wait |
Sample readout 0x8000F7DC: `blocks=count/1000`, remainder, `reg 0x16 = param-1`, `reg 0x03 = start (<<1 when CH-B enable==1)`, `reg 0x02 = shadow&~8 | single<<3 | 0x20`, wait `(addr&0x3FF)*41>>11 + 20*param` µs, burst of 1000-byte blocks with `20*param` µs gaps, release, clear bit5, rewrite reg 0x02. **Carries over from V9:** 1000-byte blocks, register 0x03 as address, register 0x02 as command/selector, burst register 0x0A. **Not seen in this routine (so not claimed for V10):** address increment 0x7D0, circular limit 0x1800, readiness register 0x0F polling. Units/meaning of `param`, reg 0x16 and the buffers' ADC code format remain U.
Not yet done: reconstruction of the acquisition-processing function 0x8001747C and the ADC→raw-buffer map (see blockers).

## 3. UART (V)
Stock main calls `0x80003254(408000000)` then `uart_init(2, 408000000, 115200, 0)` (0x800154D0-0x800154F4). UART2 pins: PD mask 0x6000 (PD13+PD14), function 3, pull 2; CCU gate 0x01C20068 and reset 0x01C202D0 bit 22; FCR 0x37; LCR 8N1 (UART0 only: even parity); divisor `((clk>>2)/baud)>>4` = 55 → ≈115 909 baud *if* the UART clock really is CPU/4 (I). TX/RX assignment between PD13 and PD14 is not stated in stock code (U); our driver configures both and drives only THR.

## 4. Backlight PWM (V call chain, role I)
PWM1 = PF5 alternate 4; library 0x80001BEC/0x80001D14/0x80001C7C: 24 MHz source, 10 kHz → period 2400, duty = percent×24, ctrl field 0x1F|enable (bit4 = active-high), channel enable bit21, period register 0x01C21008 = (period-1)<<16 | duty. Stock sets 50 % (0x32) right after PE6 goes high and before LCD init. That PF5 is the backlight is inferred from this ordering only.

## 5. PE6 / PE11 / power (unresolved — documented, not implemented)
* PE6: output, level written directly (no inversion, 0x8001D6F4). Sequence in main: high (0x8001A17C) → low → high after PWM1 init → stays high in normal operation. Written low at 0x8001C3E4 together with backlight duty 0, after saving sysParm if `settings[0x134]==0`, followed by FPGA register-6 command via 0x80005F00. That function is reached from the **gain-calibration key handler** (0x8001C2C0, key 9 in state 4), so it is not proven to be the power-off path. **No PE6 write is implemented.**
* PE11: input with pull 2, adds 0x40 to the key code (modifier). No evidence it is the power key.
* V9 power findings (skysurf R07: four-state handling, short/long events, conditional persistence, FPGA commands) are cross-generation anchors only; GPIO roles differ (V9 shift chain PD9/10/11, V10 PD17/18/19). Controlled shutdown therefore **not implemented**. Needed next: find the stock handler for the power key (not the calibration path), its timer thresholds and the latch write that follows the FPGA command.

## 6. Shift register upper bits
Our standalone app deliberately does **not** drive the 24-bit chain: initial state is known only for the low byte; the upper 16 bits (probable analog control — HC4051 select lines, HFD4 relays, PhotoMOS per community photos, C) have not been traced function-by-function. Only read-only PD11/PD12 row inputs are shown.

## 7. Hardware evidence (V9.14 board review, 2026-12-14) — classification
| Item | Class | Notes |
|---|---|---|
| F1C100s, PUYA P25Q32SH, JWT 25.000 MHz, SM74HC595D, 74HC4051, OPA2673-like, A1612, HFD4/3-S, COSMO Y214S-like | direct marking (V9.14 board) | photo reading, not V10 |
| MXT2088 dual 8-bit ADC, AGM AG1KLPQ48 FPGA | C (unmarked, external reports) | not electrically verified |
| GC9306 vs "GC0906" LCD | C | public datasheet found for GC9306; attribution of the original wording retained |
| V9.14 FPGA config 0x10C000 == H1BAN V9.15 fpga_part1.bin | byte comparison (V) | supports a shared bitstream, not part identity |
V10 (PCB V10.1.1-III) component population and GPIO map are **not assumed** equal to V9.14. The LCD init sequence's "A4 parameter count" discrepancy was not investigated this iteration (no change made to the verified 81 events).

## 8. Remaining blockers (specific)
1. Donor image and PC applications not in the mount → baseline verification utility and PC compatibility matrix pending (see USB_COMPAT_MATRIX.md).
2. Power-key handler / shutdown sequence and PE6 role.
3. Acquisition path: `0x8001747C` internals, raw buffer addresses/capacity, ADC code format, channel interleaving, trigger position, freshness counter, offset/gain correction.
4. USB: full-speed descriptor patch (needs ISR-side hook), CDC from the normal acquisition UI (the stock USB screen is modal and stops acquisition), mode 2/3 exports from V10 raw buffers (blocked by item 3), real header fields beyond run-state/chB-enable.
5. GC9306 parameter-count question; backlight polarity confirmation by measurement (Operator).
6. Clang/LLD builds of the new sources have not been run in this environment.
