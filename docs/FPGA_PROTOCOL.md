# FPGA SPI protocol (V10 / V2.0.5-III)

Tags: S stock-binary fact, R reconstructed, I inference, U unknown. Reconstruction in `v10_firmware/shared_f1c100s/src/f1c100s_spi.c`, `fpga_sample.c`, `boards/v10_pcb1011/board_fpga.c`; stock routines named in the register file `reconstructed_firmware/maps/v10_function_register.json`.

## Link
SPI1 @0x01C06000, pins PE7–PE10 (mask 0x780) alternate function 4 (0x8001CA48; pull argument at the call site is an uninitialised register, **U**). CCU gate 0x01C20060 bit 21, reset 0x01C202C0 bit 21. GCR 0x80000003, TCR 0x44 (software SS, SPOL), mode 0, FCR 0x80008000, CCR = 9 | 0x1000. 64-byte FIFO. The SPI clock input frequency is set by boot0 (not measured, **I**). Stock waits on the RX count without a bound; the standalone driver bounds every wait.

## Transactions (S; identical in stock V2.0.1/2.0.3/2.0.5: `fpga_write_reg` 0x80015468, `fpga_read_reg` 0x800153F4, `spi_write` 0x8001CB4C)
| Operation | Frame |
|---|---|
| Write register | CS low, `[reg & 0x7F][v31..v24][v23..v16][v15..v8][v7..v0]` (5 bytes, big-endian value), CS high |
| Read register | CS low, `[reg | 0x80]`, then 4 bytes big-endian |
| Sample burst | `0x8A` (= register 0x0A | 0x80) then N bytes with CS held; read in 1000-byte blocks; CS released by 0x800153B4 |
V9 hardware reads little-endian (skysurf R11): the two generations are **not** interchangeable.

## Registers with evidence
| Reg | Evidence | Meaning |
|---|---|---|
| 0x01 | S | command strobes; `reg1=1` written at start (`fpga_cmd_init`) |
| 0x02 | S | control/command selector. In the sample reader: `shadow & ~8 | single<<3 | 0x20`; bit 5 cleared afterwards and register rewritten; bit 3 set only for flag 0 with CH-B enabled |
| 0x03 | S | capture start address (`start`, shifted left by 1 when CH-B enable == 1) |
| 0x05 / 0x06 / 0x07 | I (hand analysis) | trigger / arm (bit 0) / timebase |
| 0x0A | S | burst data port (`0x8A`) |
| 0x0F | S | status (polled by `fpga_stop_if_timeout` family; **not** polled by the V10 sample reader) |
| 0x11 | S | write/read test register (0x123456); doubles as "WAVE_DUTY_CTRL" (generator duty, **I**) |
| 0x13 | I | levels |
| 0x16 | S (use), U (meaning) | `param − 1`, where `param` = ceil(points/3000) |
Everything else: **U**. No FPGA identity/version register check is made by stock code; a dead link would still let the scope run (traces missing).

## Sample readout 0x8000F7DC (S, reconstructed in `fpga_sample.c`)
`blocks = count/1000` + remainder; write reg 0x16 = param−1; reg 0x03 = start; reg 0x02 as above; wait `(addr & 0x3FF)·41 >> 11 + 20·param` µs; burst of 1000-byte blocks with `20·param` µs gaps; release; clear bit 5; rewrite reg 0x02. **Carried over from V9:** 1000-byte blocks, reg 0x03 address, reg 0x02 command, burst reg 0x0A. **Not found in V10:** 0x7D0 address increment, 0x1800 wrap, reg 0x0F readiness poll. Units of `param` and the ADC code format (beyond "unsigned, 128 = zero" as seen by the statistics routine) are **U**.

## FPGA bitstream
Normally configured by hardware; the "Upload FPGA firmware" path (UART0, lock[9]==0x28) exists in stock. A high-entropy ~150 KB block in the stock image tail is probably the payload (**I**). The V9.14 FPGA configuration at 0x10C000 equals H1BAN's V9.15 `fpga_part1.bin` by byte comparison, which supports a shared bitstream, not part identity.
