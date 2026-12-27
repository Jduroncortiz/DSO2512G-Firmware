# Firmware-to-emulator hardware interface reference (for the separate EMU-01 project)

**Purpose.** What the V10 native firmware (and, where stated, the stock V2.0.5-III application) requires from a machine model so that it reaches successive startup milestones. **Rule: the emulator adapts to the firmware.** The firmware repository contains no emulator hooks, no bypasses, no fake backends and no knowledge of an emulator; nothing here proposes any. The document needs no proprietary dump: the stock body is only a *reference for evidence addresses* (S), not an input.
**Nothing is physically validated.** A register that "works in the model" says nothing about the instrument.

Evidence categories used in every row:
* **D** directly established from the stock application (disassembly / Unicorn-equal runs; address given)
* **I** inferred (from stock behaviour, generic Allwinner F1C100s documentation, or community material)
* **N** implemented natively: exactly what the native firmware does, i.e. what the model must tolerate (source file given)
* **U** unknown or physically unverified

Evidence addresses are stock V2.0.5-III addresses. Source files are under `v10_firmware/` (`shared_f1c100s/src`, `boards/v10_pcb1011`, `targets/v10_app`). Companion documents: `V10_BOOT_AND_MEMORY_LAYOUT.md`, `FPGA_PROTOCOL.md`, `HARDWARE_ARCHITECTURE.md`, `history/UART_DIAGNOSTICS.md`, `ACQUISITION_PIPELINE.md`.

## 1. Minimum interface sequence to each milestone

The native firmware reports these milestones itself (`k_msn` in `targets/v10_app/main.c`, UART2 lines `MS <NAME>`, `#STATUS BOOT=`). The table is ordered by the code in `main()` and says what the model must provide for the milestone to be reached; "must not block" means the firmware bounds the wait and fails closed (a bounded failure parks without feeding the watchdog, which resets).

| # | Milestone / point | Firmware actions (N) | Minimum the model must provide |
|---|---|---|---|
| 0 | **ENTRY** | image flat at `0x80000000`, entry in SVC mode, IRQ/FIQ masked by `start.S`; sets UND/ABT/IRQ/FIQ stacks (`0x8003EC00..0x8003F000`, 4×256 B) and SVC stack (`0x8003F000..0x80040000`); writes watchdog key `0x14AF`; zeroes BSS; calls `main` | 32 MiB RAM at `0x80000000..0x81FFFFFF`; CPU in ARM state, SVC; write access to `0x01C20CB0` (accepted, no effect required) |
| 1 | **CLOCK** | `plat_clock_init`: writes `0x01C20200`/`0x01C20204` = `0x1FF`; `0x01C20050` = `0x00020000`; `0x01C20054` = `0x00012110`; `0x01C20000` = `(r & 0xFFFCE0CC) \| 0x1000 \| 0x80000000`; polls bit 28 of `0x01C20000` up to 0xFFF reads | register file with read-back; **bit 28 of `0x01C20000` must read 1 within 4095 reads of the enable** (otherwise `main` returns 4 and the firmware parks, a *bounded* failure) |
| 2 | exception vectors | 8 `ldr pc` words + 8-word literal pool written to physical address 0 | RAM (or a vector window) at address 0 that accepts word writes |
| 3 | **MMU** | `plat_mmu_table` builds 4096 section entries (`(i<<20)\|0xC12`; DRAM sections `0x800..0x81F` `0xC1A`) at the 16 KiB-aligned `.ttb`; CP15: `c7,c7,0` (invalidate), `c2,c0,0` (TTB), `c7,c10,4`, `c8,c6,0`, `c8,c5,0`, `c3,c0,0` = 1 (domain 0 client), `c1,c0,0` \|= 1 (MMU), then \|= `0x1000` (I-cache), then \|= 4 (D-cache) | ARM926EJ-S CP15 c1/c2/c3/c7/c8 semantics; an MMU that honours the section table. Identity map: translation can be an identity pass-through if cacheability is ignored. No DMA, so cache maintenance needs no model beyond acceptance |
| 4 | PE6 / port E | `plat_latch_assert` (PE6 data high, then output, pull-down) → `plat_latch_release` (PE6 low) → `plat_latch_assert` (high) later | PIO port E at `0x01C20800+0x24*4`: CFG, DAT, PUL. Level is observable only; PE6 role **U** |
| 5 | timer1 | `f1c_timer1_init`: `0x01C20C24` ← `0xFFFFFFFF` (interval), `0x01C20C20` ← `0x34`, then `0x36`, poll until bit 1 clears (≤ 2,000,000 reads), then \|= 1; `f1c_timer1_cur` reads `0x01C20C28` and expects a **down-counter** | bit 1 of `0x01C20C20` (reload) must clear; `0x01C20C28` must decrement at about 3 MHz of *emulated* time (nominal 3,000,000 ticks/s; the firmware's `delay` and 15 ms/50 ms/200 ms software timers are built on it) |
| 6 | UART2 | CCU `0x01C20068` \|= 1<<22, `0x01C202D0` clear then set 1<<22; PD13/PD14 function 3; IER 0, FCR `0x37`, MCR 0, DLAB, divisor `(408e6/4)/115200>>4 = 55`, LCR 3; transmit polls `LSR (0x01C25814) & 0x20` | THR empty (bit 5) set; bytes written to `0x01C25800` form the diagnostic stream (see section 3). **Divisor 55 is I** (UART clock = CPU/4) |
| 7 | **LCD** | `v10_lcd_start`: GPIO bit-bang on port D (PD0–7 data, PD8 WR, PD9 RS, PD10 CS), 81-event controller init, window DCS `0x2A/0x2B`, RGB565 pixels, fill black | see section 5 |
| 8 | PWM / backlight | PF5 function 4, PWM1 10 kHz, 50 % (`0x01C21000`) | PWM block accepting the writes; polled completion bounded |
| 9 | **FPGA_XPORT** | `v10_fpga_init`: SPI1 (`0x01C06000`) init, PE7–PE10 function 4 | see section 6 |
| 10 | **FPGA_LINK** | `app_init`: reg 1 ← 1 (`fpga_cmd_init`), reg `0x11` ← `0x123456`, read reg `0x11`; **must equal `0x123456`** | an FPGA model with at least registers 0x01 and 0x11 as read/write words. Any other read-back faults the application (`FPGA_ERR_STATE`) and the firmware keeps running without traces; the watchdog policy then resets the unit |
| 11 | watchdog enable, LRADC | `0x01C20CB4` \|= 1; `0x01C20CB8` interval 0xB<<4, bit 0; LRADC `0x01C23400` ← `(r & 0x00FFC082) \| 0x02000261` | accept the writes. If the model implements the watchdog, it must see key `0x14AF` at `0x01C20CB0` at least once per feed interval (≤ 1 s of emulated time; the timeout in seconds is **U**) |
| 12 | NOR (read-only) | SPI0 `0x01C05000` + PC0–PC3 function 2; reads with opcode `0x03`, 24-bit address | a W25Q32JV-compatible read model of **4 MiB** (flash content is the *user's* private image; the firmware tolerates an erased/empty flash: `NOR_FAIL` or defaults, section 8) |
| 13 | **FE_READY** | front-end shift chain on PD17/PD18/PD19 (24-bit words), vertical offset DAC through FPGA reg `0x13` | shift register model optional (the firmware only drives it); FPGA reg `0x13` write accepted |
| 14 | **ACQ_READY** | acquisition config writes (regs 0x01, 0x02, 0x03, 0x05, 0x06, 0x07, 0x08, 0x0B, 0x0C, 0x0E, 0x16) and arming; `ACQ_READY` is set when the session state machine reports READY | register write acceptance is sufficient for READY; **completion** needs section 7 |
| 15 | **USB** | polled MUSB device driver | section 9. If absent the firmware reports `USB_FAIL`/`USB INACTIVE` and keeps running |
| 16 | **LOOP** | main loop: `wd_service`, `app_step`, key scan every 15 ms, power-key machine every 15 ms | everything above; keys read as "no key" |

Concretely the **smallest model that reaches `LOOP` with a degraded instrument** is: RAM, CP15, the CCU PLL lock bit, timer1 down-counter, UART2 THR-empty, PIO (DAT write/read-back for port D and E), SPI1 with FIFO semantics plus an FPGA that echoes register `0x11` and accepts other writes, and a SPI0 whose reads return anything (erased `0xFF` is fine: the settings marker check fails and defaults are used, `NOR_FAIL`/default path). The LCD can be a sink for GPIO writes. The firmware then runs and shows "no capture" because no acquisition completes (section 7). `USB` may be absent.

## 2. Processor, memory map, linker layout, entry conditions

| Item | Evidence | Detail |
|---|---|---|
| Entry condition | **D** (boot0 copy and jump), **N** | SVC mode, IRQ/FIQ masked, MMU/caches off assumed but not required (the native app invalidates caches and builds its own table); DRAM initialised by boot0; app body at `0x80000000`; **U**: PLL/clock state, watchdog state, PE6 state left by boot0 (BROM/boot0 state is not modelled by the firmware: it reprograms what it uses) |
| Image header | **D** (`V10_BOOT_AND_MEMORY_LAYOUT.md` §1) | 32 B at flash `0x30000` (`FF*8`, `.EXE`, word, size at +0x10, `EXEC`, zeros); body flat to `0x80000000`; no checksum. An emulator that loads the flat body directly may skip boot0 |
| Memory map | **N** (linker map, `v10_app.ld`) | `.text` from `0x80000000`; `.bss` after it (zeroed by `_start`); `.ttb` 16 KiB aligned; stacks at `0x8003EC00..0x80040000`; **no heap, no `.data`** (linker ASSERT). Current standard build: 96,944 B text, BSS ends before `0x80028000` (`FW_DEV_01_HANDOFF.md` has exact sizes) |
| Stock memory use (for stock-image emulation only) | **D** | stock TTB `0x800A0000`, RW `0x8009E094..0x812088B0`, stacks `0x81FB5000..0x82000000`; the native image uses none of these |
| Processor modes, vectors, stacks | **N**, **D** (stock copies a vector block to 0) | vectors at address 0, 8 slots `ldr pc,[pc,#0x18]`; handlers record kind/LR in `plat_last_exception` and park without feeding; interrupts are **never enabled** (no IRQ handler runs). `INTC` access exists only as an unused constant. An emulator need not model the interrupt controller for native boot |
| CP15 | **D** (stock `0x8001D5DC`), **N** | only the operations in table row 3; no CP15 read except `c1,c0,0`. TLB ops accepted. Domain 0 client, `AP=3` sections; DRAM write-through cacheable (C=1,B=0) |
| Endianness / width | **D** | little-endian, 32-bit register accesses except: byte stores to SPI TXD, byte loads from SPI RXD, byte access to MUSB `POWER/INDEX/INTRUSB/FADDR/VEND0`, halfword access to MUSB CSR/MAXP/INTR*/FIFO-address (section 9), byte write to `USB_PHYCTL` |

## 3. UART2 diagnostics (what an observer sees)

| Item | Evidence | Detail |
|---|---|---|
| Port | **D**/**I** | UART2 base `0x01C25800` (`0x01C25000+0x400*2`), pins PD13/PD14 function 3; which pin is TX **U**; 8N1, ≈115,909 baud if UART clock = CPU/4 (**I**) |
| Registers used | **N** | `+0x00` THR/DLL, `+0x04` IER/DLH, `+0x08` FCR (`0x37`), `+0x0C` LCR, `+0x10` MCR, `+0x14` LSR (bit 5 THRE polled with a finite budget) |
| Output (N) | `main.c` | `\r\nDSO2512G V10 NATIVE R25 (NOT HARDWARE VALIDATED)\r\n` (the DIAG build adds `DIAG BUILD`); `MS <NAME>` per milestone, one `MS CATCHUP` line for milestones reached before the UART existed; `FPGA LINK OK` / `FPGA FAIL`; `USB CDC READY (UNVALIDATED)` / `USB INACTIVE`; `KEY 0x..` per key event; `PWRKEY SHORT/LONG`; `FAULT err=0x..`. A repeating banner means a restart loop (the watchdog is armed by boot0) |
| Stock (D) | `0x800158CC` | `Wellcome to dso1511e...` printed twice (before and after init), `fpga configure succeed...`, `TEST WAVE_DUTY_CTRL= %x` (FPGA reg `0x11` self-test, value **not compared** by stock) |

## 4. Clock, timer, GPIO, PWM, watchdog, LRADC, battery, power

| Interface | Evidence | Register / sequence | Response semantics the firmware depends on |
|---|---|---|---|
| CPU PLL | **D** (`0x80003254`), **N** | see table row 1; PLL N=17→408 MHz is **I** (A) | bit 28 lock |
| Timer1 | **D**/**N** | `0x01C20C20` ctrl, `+4` interval, `+8` current | down-counter; ≈3 MHz nominal (**I**) |
| PIO | **D**/**N** | base `0x01C20800`, port stride `0x24`: CFG0..3 at `+0..0xC`, DAT `+0x10`, PUL `+0x1C..` ; ports A..F = 0..5 | DAT is read-modify-written (LCD and panel bits share port D with UART pins and inputs): reads must return the last written output bits; input bits (PD11, PD12, PE11) come from the board model |
| PWM1 (PF5), PWM0 (PE12) | **D** (`0x8001AC40`, `0x8001ABE8`), role U | `0x01C21000` block | completion polled with a budget |
| Watchdog | **D** (`0x800047C4`, feed key `0x14AF`), interval code `0xB`, **N** policy | `0x01C20CB0` key, `0x01C20CB4` cfg, `0x01C20CB8` mode | reset on expiry is the *intended* observable of a fault (`FW_DEV_01_HANDOFF.md` §fault policy); timeout seconds **U** (generic table suggests ≈16 s, **I**) |
| LRADC / battery | **D** (`0x80014BC0`, `0x80019E7C`), **N** (`power.c`) | `0x01C23400` ctrl, `0x01C2340C` data (`&0x3F`); first 2 samples ignored, 3 consecutive low samples request shutdown (request only) | return a stable value (e.g. a healthy code); a low value only **records** a shutdown request, nothing is executed |
| Power key | **D** (`0x8001A1E4`), **N** | PE11 (`PIO E DAT bit 0x800`) sampled every 15 ms | level semantics U; `0` = no key press |
| Shutdown | **N**: disabled | `V10_SHUTDOWN_ENABLE` off; PE6 never released after startup | nothing to model |

## 5. LCD (320×240 RGB565, GPIO bit-bang)

| Item | Evidence | Detail |
|---|---|---|
| Pins | **D** (`0x8000198C`, `0x80015220`, `0x80015250`) | port D: PD0–7 data, PD8 WR, PD9 RS (0 = command), PD10 CS (mask `0x7FF`) |
| Command | **D**/**N** (`board_lcd.c`) | `PD = (PD & ~0x7FF) \| c; PD \|= WR; PD \|= RS\|CS` → WR rising edge latches with RS=0, CS ends high |
| Data | **D**/**N** | `PD = (PD & ~(WR\|CS\|0xFF)) \| d \| RS; PD \|= WR; PD \|= CS` |
| Pixel stream | **D**/**N** | begin: CS low; per pixel: high byte on PD0–7, WR high, low byte, WR high; end: CS high. Two WR rising edges per RGB565 pixel (high byte first) |
| Init | **D** (`0x80014EEC`, 81 events) | table is stock-derived and local only (`tools/extract_lcd_init.py`); a model should treat the controller as a command/parameter sink; part number **U** (a GC9306-class controller is community-suggested, **I**); the "A4 parameter count" discrepancy is open (community item 9) |
| Window | **D** (`0x80015194`) | DCS `0x2A` / `0x2B` with 16-bit big-endian bounds, then memory write |
| Observable result | **N** | after init the firmware fills black; the live view paints `PX=10, PY=26, PW=300, PH=160` plus text; no framebuffer in RAM |

## 6. SPI0 (NOR), SPI1 (FPGA), FPGA registers

**SPI engine semantics the native driver requires (D from stock; N in `f1c100s_spi.c`):** CCU gate `0x01C20060` bit (SPI0: 20, SPI1: 21), reset `0x01C202C0` same bits; `GCR` (+4) ← `0x80000003`, poll bit 31 clear; `TCR` (+8) ← `0x44` (mode 0, software SS owner, SPOL); `FCR` (+0x18) ← `0x80008000`; `CCR` (+0x24) ← `divider | 0x1000` (SPI1: 9, SPI0: 3); per transfer ≤ 64 B: `MBC` (+0x30)=n, `MTC` (+0x34)=n (or 0 for read-only), `BCC` (+0x38)=n (or 0), bytes to `TXD` (+0x200, byte stores), `TCR` \|= `0x80000000` (XCH), then poll `FSR` (+0x1C) low byte ≥ n, then read n bytes from `RXD` (+0x300). **The model must make RX FIFO count reach n after XCH**; chip select is the `TCR` SS_LEVEL bit (0x80 deasserts, `&~0xB0` asserts).

| Item | Evidence | Detail |
|---|---|---|
| SPI0 NOR | **D** (`0x8001C9E8`), **N** (`nor_ro.c`) | pins PC0–PC3 function 2; read frame `03 A23..A16 A15..A8 A7..A0` then data; **only opcode `0x03` is ever issued** (tool-checked: `make audit-ro`); no write enable, erase, program or status read. Settings at `0x2B0000` (0x159 B, marker byte 344 = `ACQ_SET_MARK`), calibration `0x2B1000` (0x8E B), saved-image index `0x2F2000`, slots `0x2F3000+n*0x800` |
| SPI1 → FPGA | **D** (`0x8001CA48`, `fpga_write_reg 0x80015468`, `fpga_read_reg 0x800153F4`) | pins PE7–PE10 function 4, divider 9 |
| FPGA write register | **D** | CS low; bytes `[reg & 0x7F][v31..24][v23..16][v15..8][v7..0]`; CS high |
| FPGA read register | **D** | CS low; `[reg \| 0x80]`; read 4 bytes big-endian; CS high |
| FPGA sample burst | **D** (`0x8000F7DC`), **N** (`fpga_sample.c`) | `0x8A` (= reg `0x0A` \| 0x80) with CS held, N data bytes read in 1000-byte blocks; the firmware **writes reg 0x16 ← param−1, reg 0x03 ← start, reg 0x02 shadow with bit 5**, waits `(addr & 0x3FF)*41>>11 + 20*param` µs, bursts, releases CS, clears bit 5, rewrites reg 0x02 |
| Registers with evidence | **D**/**I** (`FPGA_PROTOCOL.md`, `acq_ctrl.h`) | `0x01` command strobe (INIT 1, REG2_A 2, REG2_B 4, LATCH 0x10, START 0x40, FORCE 0x80); `0x02` control; `0x03` start address; `0x05` trigger word (field meaning I); `0x06` arm (bit 0) / generator bits (reg6 `GEN_R6_OUT`, `GEN_R6_TBL`); `0x07` timebase word; `0x08` / `0x0E` windows (+0x400); `0x09` trigger position (read); `0x0B` depth; `0x0C` count; `0x0F` status (not polled by the V10 sample reader); `0x10`/`0x11` generator (reg `0x11` also the link test); `0x12` read by AUTO; `0x13` vertical-offset DAC word (`A \| B<<12`); `0x14` frequency counter (read); `0x16` `param−1`. **Meanings beyond these are U** |
| ADC data format | **D**/**I** | unsigned bytes, 128 = zero, 1 byte/sample/channel; buffer order channel A then B; interleave in FPGA memory **U** |
| Endianness | **D** | V10 reads big-endian 32-bit words (V9 differs, `FW_DEV_01_V9_V10_ARCHITECTURE.md`) |

## 7. Acquisition readiness and data transfer

| Step | Evidence | Firmware behaviour (N) | What the model must do for a capture to **complete** |
|---|---|---|---|
| Configure | **D** (`0x800070F8`, `0x8000FA28`…), **N** | `acq_apply_config`: regs 2, 7, 5, 6/arm, 8, 0xE, then cmd `0x02`, `0x04`; trigger regs via `acq_write_trigger` | accept writes |
| Arm / start | **N** | `ACQ_CMD_START` (0x40) in reg 1; AUTO sweep uses `ACQ_CMD_FORCE` (0x80) | – |
| Completion | **I** (stock ring/state machine `0x8001B314`; **no readiness poll in V10**, community item 3) | the trigger state machine (`acq_trig_tick`) decides triggered/auto-timeout from the **FPGA trigger-position register and the software timers**, then reads samples | the model must return a plausible trigger position (reg `0x09`) and let the 200 ms/60 ms timers expire; **exact completion handshake is U**: emulator authors should treat completion as an open parameter and expose it as model configuration, not hard-wire it into guesses |
| Data transfer | **D**/**N** | as table section 6 (burst `0x8A`) | return the sample bytes the model's synthetic or recorded signal defines (offset binary, 128 = 0) |
| Roll mode | **D** (`0x8001747C`), **N** | one `fpga_sample_read` per channel every 200 ms from the clamped ring start | continuous ring |
| Frequency counter | **D** (`0x8000F3F0`), **N** | reg `0x14` read, raw count/gate | raw value; units/reference clock **U** |

If no capture ever completes the firmware stays in `LOOP`, draws the "no waveform" state and keeps feeding the watchdog; nothing else is required.

## 8. Settings / flash content contract (what an emulator author must understand, without any dump)

* Settings blob 0x159 B at `0x2B0000`: byte 344 must equal `ACQ_SET_MARK` or the firmware uses defaults and treats calibration as stock defaults (`APP_GAP_CALIB`). An erased flash (`0xFF`) therefore yields a **working default instrument** (`img_from_flash = 0`).
* Calibration 0x8E B at `0x2B1000`: loaded only when settings were valid; four per-mille gains at record bytes `0x7E..0x8D` validated 500..1500, otherwise defaults (`nvm_cal.c`).
* Everything else read from NOR (saved images) is optional and only used by the read-only viewer.
* The firmware never writes NOR. **A model that rejects or ignores any SPI0 opcode other than `0x03` is correct; a model that observes one has found a firmware bug.**

## 9. USB (MUSB device, polled)

| Item | Evidence | Detail |
|---|---|---|
| Base / FIFOs | **D** (`0x80003F90..0x80004764`, ISR `0x800204A8`) | `0x01C13000`; FIFO `base + 4*ep`; `POWER +0x40` (b), `INDEX +0x42` (b), `VEND0 +0x43` (b = 0, PIO), `INTRTX +0x44` (h), `INTRRX +0x46` (h), `INTRTXE +0x48`, `INTRRXE +0x4A`, `INTRUSB +0x4C` (b: 1 suspend, 2 resume, 4 reset, 8 SOF, 0x10 connect, 0x20 disconnect, 0x40 sessreq, 0x80 vbuserr) |
| Init (N, `usb_musb.c`) | **D** | CCU `0x01C200CC` \|= 2 then \|= 1 (PHY); `0x01C20060` \|= 1<<24, `0x01C202C0` \|= 1<<24; PHY tuning through `USB_PHYCTL` byte writes (`0x0C←1`, `0x20←0x14` (length 5), `0x2A←3` (length 2)); `0x01C00004` `[1:0]=01`; `USB_ISCR` forced device/VBUS valid; `VEND0 = 0`; interrupt enables 0, flags cleared; `POWER` SOFTCONN **off**, then connect: HSEN on, ISOUPDATE off, `INTRUSBE` suspend/resume/reset/disconnect |
| Enumeration | **N** | CDC-ACM device descriptor, bulk IN/OUT endpoints, class requests; VID/PID `0x0483:0x5740` (**ST's; distribution restriction unresolved**) |
| Interrupts | **N** | none used; `usb_musb_poll` is called from the main loop; the interrupt controller is never enabled |
| Protocol | **N** | `docs/V10_NATIVE_PROTOCOL.md` (`#VER`, `#CAPS`, `#STATUS`, `#WAV2/#WAV3`, `#MEAS`, `#ZPAN`, …) |
| Unknown | **U** | real-host enumeration (FS and HS), PHY register semantics beyond the stock access pattern |

## 10. Keys / panel

| Item | Evidence | Detail |
|---|---|---|
| Matrix | **D** (`0x80012698`, `0x80012934`, `0x80012764`, `0x80010DD0`) | shared 24-bit shift word: PD17 data, PD18 latch (strobe after 24 bits), PD19 clock (rising edge). Scan step *i* (0..7) drives bits `0xFF` with bit *i* low in the low byte, shifts, waits (~10 units), samples PD11 then PD12 (`PIO D DAT & 0x1800`), restores and shifts again. Key code = `8*(row−1) + (step+2)` (row 1 = PD11, row 2 = PD12); PE11 adds `0x40`; state machine on a 15 ms timer: release → event, long press after 50 ticks adds `0x80` |
| Model | N | a panel model must latch the 24-bit word on the PD18 strobe and drive PD11/PD12 from the pressed key and the walking column. Keys not pressed ⇒ PD11 = PD12 = high or low per pull configuration (input pull field 2): **polarity of "pressed" is U**; observed key codes are in `V10_PHYSICAL_KEY_OBSERVATIONS.md` (observation sheet only; no physical result is recorded there) |
| The same shift chain | **D** | also carries the analogue front-end control bytes (relays, coupling, attenuators) in the upper bits. A model that only needs keys can ignore the upper byte |

## 11. What is explicitly not provided and why
* **boot0 / DRAM controller / lock block:** not part of the native image, per-unit and private. An emulator may start directly at the app entry with DRAM present.
* **FPGA bitstream and real timing:** no model of the capture logic can be validated offline; keep it configurable.
* **Calibration record:** per unit and private; defaults apply for an erased flash.
* **Firmware-side concessions:** none requested. If a model cannot support a behaviour, the *model* should document the gap; the firmware will not change to accommodate an emulator.

## 12. Reference cross-index
| Need | File |
|---|---|
| startup order | `targets/v10_app/main.c` |
| platform (CCU, watchdog, LRADC, MMU, PE6) | `shared_f1c100s/src/platform.c`, `f1c100s_startup.h` |
| timer, UART, PIO, PWM | `f1c100s_timer.c`, `f1c100s_uart.c`, `f1c100s_pio.h`, `f1c100s_pwm.c` |
| SPI engine, NOR, FPGA transport | `f1c100s_spi.c`, `nor_ro.c`, `boards/v10_pcb1011/board_fpga.c`, `fpga_sample.c` |
| LCD | `lcd_ctrl.c`, `boards/v10_pcb1011/board_lcd.c`, `board_pins.h` |
| front end and keys | `frontend.c`, `keypad.c` |
| acquisition registers | `acq_ctrl.h`, `acq_settings.c`, `acq_trig.c`, `acq_session.c` |
| USB | `usb_hw.h`, `usb_musb.c`, `usb_dev.c`, `usb_cdc.c`, `dso_proto.c` |

## 13. FW-DEV-02 additions: stopped navigation, cursors, native measurements (minimum emulator capabilities)

**Rule unchanged: the emulator adapts to the firmware; no firmware bypass exists or will be added for a peripheral model.**

| Feature | What the firmware does on the hardware interface | Minimum model capability |
|---|---|---|
| Cursors (`cursor.c`, `app_view.c`, `#CUR?`) | **Nothing.** Cursor state lives in RAM; a cursor move performs **zero FPGA/SPI writes** and does not touch the settings image (host-tested: write counter stays 0). Drawing uses the same LCD path as the trace. | LCD only |
| Native measurements (`meas_native.c`, `#MEASX`) | **Nothing.** Pure arithmetic on the retained CPU-side samples; refuses resampled (`s[0xEF]!=0`) and partial-roll captures | none |
| Stopped navigation, H-POS (`CTL_H_POS` while `s[0]==0`) and stopped zoom pan (`CTL_ZPAN`) | Re-reads the **already captured FPGA ring** with a new window: per read pass, writes to regs `2, 3, 0x0B, 0x0C` and command `0x10` (LATCH), polls status (reg `0x0F`), then the max/min burst (`0x0A`, 2 passes, len ≤ 1000). **It never writes START (`0x40`) or any arm register and never starts a new acquisition.** Host test observed register-write mask `0x44A59EE` for the whole navigation (includes the shared setup writes; no `0x40` value, no write to reg 6). | A ring that **keeps its content while stopped** and returns stable max/min bytes for repeated reads at different start offsets; LATCH must not clear the ring |
| Failure behaviour | A failed burst restores the previous view; a fault goes through the existing `APP_FAULT` path | return an error from `burst_read` to exercise it |

Not established and therefore **refused** by the firmware (the emulator need not support them for these features): stopped navigation with the resampled path (`s[0xEF]!=0`), the normal-sample source (`s[0xF4]==1`), roll mode, and Limit mode.

Stock evidence for the stopped-state behaviour: the stock main loop (`0x80015800–0x80015A60`) calls the worker `0x8001747C` at timer cadence regardless of RUN/STOP and reads the FPGA ring from `s[0x44]−s[0x30]` via `0x8000F7DC`; the read primitive never writes START/ARM. Key handler `0x8001425C` (keys 6/8) was exercised in Unicorn on 1500 random settings images (script `tests/emu_diff_r25_hpos.py`, private vectors stay local): horizontal position 333/333 and zoom pan 793/793 equal.

## 14. FW-DEV-03 additions: retained captures, math channels, FFT (contracts for EMU-03)

**Rule unchanged: the emulator adapts to the firmware; no firmware bypass exists or will be added.** FW-DEV-03 is available as a local firmware target (build from branch `feature/fw-dev-03-dsp-and-retained-captures` with the local stock body); evidence is requested only once EMU-03 completes acquisition cycles.

### 14.1 Hardware interface impact
| Feature | FPGA / SPI / LCD behaviour | Minimum model capability |
|---|---|---|
| Math channels, FFT, timing contract (`dsp.c`, `app_dsp.c`) | **No FPGA/SPI traffic at all.** Pure integer arithmetic on the CPU-side raw samples of a completed capture (`ses.buf[0/1]`). | an emulator that completes one acquisition (START/FORCE → reg 0x0F bit 0, LATCH → bit 1, burst read of `count` bytes per channel) is sufficient |
| Retained capture after STOP | After STOP the firmware performs **no** START (0x40) / ARM (reg 6) and no capture burst; its idle loop still writes regs 1 and 2 (service writes, 2 per step in the host model, purpose not further analysed) and, with the max/min ring path, only the re-read passes of stopped navigation (writes to regs 2, 3, 0x0B, 0x0C, command 0x10, poll bit 1, burst) when H POS / zoom pan is used | the ring read-back path must exist; STOP alone causes no START/ARM and no sample burst (idle service writes to regs 1/2 remain) |
| Spectrum / math drawing | Same LCD bit-bang path as the trace panel: more `lcd_fill_rect`/vline/glyph windows per frame (spectrum ≈ 300 vlines + ≈ 12 text lines; math trace ≤ 300 vlines + 1 label) | LCD model must tolerate ≈ 2× the panel pixel writes of a plain trace frame |

### 14.2 Acquisition metadata the DSP relies on (what the model's data must make consistent)
`capture identity` = session counter `rec.seq` (increments per completed capture); `count` bytes per channel (≤ 3000); `param` = read decimation (reg 0x16 ← param−1; `param==1` ⇒ undecimated); flags `partial`, `roll`, `interp` (all 0 for a plain raw capture); rate word `s[0xD0]` (Hz, inferred) in the settings image; per-channel vdiv/position/probe words; both channels read in the same cycle (`chmode==1`) with equal `count`. A model that delivers different channel lengths, a changing `count` mid-capture, or a rate unrelated to its sample clock will make the firmware **refuse** math (`DM_ERR_LEN/TIMING`) or report no frequency axis — that is correct behaviour, not a firmware defect.

### 14.3 DSP result metadata (USB, read-only)
`#MATH?` and `#FFT?` report `CAP` (current capture), `RESULT_ID` (capture the result was computed for), `CURRENT`, status tokens (`OK`, `ABSENT`, `ID`, `LEN`, `TIMING`, `VDIV`, `OP`, `NODATA`, `SIZE`), timing token (`NOMINAL`, `UNSCALED`, `BASIS`, `PARTIAL`, `ROLL`, `RATE`, `NODATA`), `FREQ=NOMINAL|NA`, `BASIS=RAW`, `ENVELOPE=NEVER`, `CAL=NONE`. Units: `UV`, `MV2`, `MILLIRATIO`, `PEAK_AMP_Q8` (1/256 code), `BIN_MHZ`/`PEAK_MHZ` (milli-Hz). `#CUR?` additionally reports `NAVAIL=` (why stopped navigation is or is not available).

### 14.4 Evidence requested from EMU-03 (real screenshots + execution evidence, no mock-ups)
1. Math channel trace for each of `A+B, A−B, B−A, A×B, A÷B` (and a divide-by-zero gap) with the label `M <op> <scale>/DIV`.
2. Spectrum view: rect and Hann, 256/512/1024, the dominant marker, axis labels; the `BIN k (NO FREQ)` case for a decimated capture and the nominal-frequency case for `param==1`; the error state (e.g. channel B off).
3. Cursors (V, T, V+T) on the retained capture and enhanced measurements (`#MEASX,A|B`).
4. Retained-capture navigation: RUN → STOP → `#MEASX`, `#MATH?`, `#FFT?` return the same `CAP`/`RESULT_ID` before and after STOP; H POS / zoom pan while stopped; an FPGA write log showing **no START/ARM and no sample burst** while stopped without navigation (only the regs 1/2 service writes) and only the documented read passes with navigation; `NAVAIL=` for resampled / normal-sample / roll.
5. A frame-timing trace (emulated instruction or time counts per frame with math and FFT enabled).
Not claimed: any physical result. Layout overlaps found by the model are to be reported as defects only with the screenshot and the exact coordinates, as in EMU-02.
