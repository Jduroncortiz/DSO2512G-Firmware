# Project status

> **Experimental firmware. Not physically validated and not intended for general installation. Hardware evaluation must follow the documented backup, recovery qualification and controlled commissioning procedures.**

**DEVELOPER PREVIEW — NOT PHYSICALLY VALIDATED.** Evidence tags: **S** stock-binary fact · **R** reconstructed from disassembly · **H** host-tested (software only; says nothing about electrical behaviour) · **I** inference · **U** unknown · **HW** hardware-validated. **No row below has HW status.** "Implemented" means source exists and compiles; it never means "works on the instrument".

## Track A — standalone reconstructed V10 firmware (`v10_firmware/`)
R21: native roll acquisition path (worker fetch, display/worker timers, USB display+measurement export; raw export off), dist-check fix; hardware behaviour of the roll ring unvalidated, AUTO/zoom view/fast-timebase still open (`docs/V10_R21_REPORT.md`).
R23: native fast-timebase interpolation, native zoom, PE11 key machine (not settling; no stock settling machine found); blockers in `docs/V10_R23_REPORT.md`; not hardware validated.
R22: native AUTO setup (dispatcher, vertical + timebase stages Unicorn-equal; bounded lifecycle on the native transport; local key only, read-only status); AUTO behaviour on hardware, key label and analogue settling unvalidated.
R20: zoom key + AUTO timebase stage reconstructed (not wired), boot0 handover evidence, PE6/watchdog/stack work; remaining blockers in `docs/V10_R20_REPORT.md`. Not physically validated.

*R14 (branch `v10-r14`, experimental): key scanning, controls, nominal measurements; `docs/V10_R14_REPORT.md`, `docs/V10_STOCK_FUNCTION_INVENTORY.md`.*

*R13 (branch `v10-r13`, experimental): native waveform pipeline/renderer, read-only SPI0 NOR driver, settings and calibration retrieval, raw-code measurements; not physically validated. Details: `docs/V10_R13_REPORT.md`.*

| Component | Source | Status | Notes |
|---|---|---|---|
| F1C100s startup / entry | `targets/lcd_bringup/start.S`, `lcd_bringup.ld` | R, compiles | Designed to be loaded by stock boot0 (DRAM/clocks already configured, **S**); **never physically demonstrated to boot**. Not tried via FEL. |
| Memory layout / linker | `targets/lcd_bringup/lcd_bringup.ld` | R, links | No `.EXE/EXEC` header is produced: the ELF/bin is not a flash image. |
| System init, timer | `shared_f1c100s/src/f1c100s_timer.c` | R, H | Timer1/OSC24M delays; waits return status (poll budget, not calibrated wall-clock time). |
| UART | `f1c100s_uart.c` | R, H | UART2 on PD13/PD14, divisor formula from stock (`uart_init`, **S**); TX/RX pin assignment **U** (driver configures both, drives THR only); clock 408 MHz is **I**. |
| PIO | `f1c100s_pio.c` | R, H | Matches stock `gpio_config` behaviour in tests. |
| PWM / backlight | `f1c100s_pwm.c` | R, H | PWM1 on PF5, 10 kHz; that PF5 is the backlight is **I** (call order). |
| LCD init + graphics | `lcd_ctrl.c`, `lcd_init_seq.c`, `board_lcd.c`, `gfx.c` | R, H | 81-event init sequence extracted from the stock instructions; GPIO bit-bang interface (not TCON/DEBE, **S**). Controller part number is **U** (public discussion points to GC9306, unconfirmed). |
| Front-panel inputs | `board_panel.c` | R, H | Read-only PD11/PD12 rows; the 24-bit shift chain is **not** driven (upper 16 bits unknown). |
| FPGA SPI1 link | `f1c100s_spi.c`, `board_fpga.c` | R, H | SPI1 @0x01C06000, `[reg&0x7F][val BE32]` write, `[reg|0x80]`+4 B BE read (**S**). All driver waits are bounded (stock waits are unbounded). |
| Burst sample acquisition | `fpga_sample.c` | R, H | Mirrors the 0x8000F7DC read sequence; register 0x16 / 0x02 semantics **U**. |
| Acquisition ring arithmetic | `acq_plan.c` | R, H | Bit-exact with stock arithmetic incl. signed 64-bit divide; checked variants marked DEV. |
| Runtime support | `aeabi_div.c` | R, H | Division helpers; no libgcc linked. |
| Application | `targets/lcd_bringup/main.c` | R, compiles | Diagnostic status page + panel row display. No FPGA access, no PE6/power latch writes, no shutdown. |
| Capture control (R9) | `acq_ctrl.c` | R, H, ARM-model differential | setup_capture, trigger position, trigger word, arm/disarm, status; timebase 0x8000FA28 **not** reconstructed (U). |
| Acquisition session (R9) | `acq_session.c` | R (I for the wait order), H | Bounded capture cycle, validity flag, fault state; no data is synthesised. |
| Measurement loop (R9) | `meas_acc.c` | R, ARM-model differential | Accumulation loop only; post-loop normalisation/RMS **U**. |
| Application lifecycle (R9) | `targets/v10_app/` | R, compiles, H | Stays in NO_CONFIG until a configuration source exists; no hardware run. |
| Host tests | `tests/test_v10_host.c`, `test_r5_host.c`, `test_r9_host.c` | H | run under ASan/UBSan (`BUILD_INSTRUCTIONS.md`, `verification/verify_package.sh`; development checks: `verification/verify_development.sh`). |
| Minimal V10 target | `arm_build/minimal_v10/` | compiles | Early minimal UART/boot probe; its README predates the R5 drivers. |
| Boot on hardware, display output, UART output | — | **U** | Never run. |

**Not claimed:** a complete replacement of the stock firmware; an oscilloscope application; calibrated measurement; trigger; power management.

## Track B — modified stock firmware R8.1

| Component | Source | Status |
|---|---|---|
| Patch mechanism: 16 hash-checked edits, relocated scatter table, heap base moved, extension region 0x81209000–0x81211000 | `patcher/`, `manifests/r8_1/`, `docs/history/PLACEMENT_STATUS.md` | S/R/H |
| USB CDC transport on the stock stack (RX hook, TX path, mode selection 4→2) | `gen3_usb.c`, `gen3_hooks.S` | R/H |
| Descriptor correction (five bulk endpoint descriptors follow live speed) | `gen3_usb.c` (`gen3_usb_desc_sync`, EP0 hook) | S/R/H |
| Connection-epoch handling (rings, parser, reply, WAV state, queued keys dropped on every new link) | `gen3_usb.c`, `gen3_cmd.c` | R/H |
| Bus-reset packet-size state correction | `gen3_usb_bus_reset` (clears `[0x8009E591]`) | S/R/H; timing relative to chirp completion **I** |
| Non-modal CDC (`#MODE,LIVE`) | `gen3_usb.c`, `gen3_hooks.S` (`gen3_screen_enter/backedge`) | R/H; repaint, link survival, acquisition resume, settings persistence **U** |
| Stock mass-storage fallback (`#MODE,MSC`; physical key fallback after 20000 idle polls without CDC traffic) | `gen3_usb.c` | R/H; poll-count calibration **U** |
| `#WAV2,1`, `#FREEZE`, `#UNFREEZE` (legacy framing; display waveform) | `gen3_wave.c` | R/H |
| `#WAV3,1` raw buffer snapshot export | `gen3_wav3.c` | R/H |
| Remote keys `#KEY` | `gen3_key.c` | R/H; **all keys denied** in the ARM build (mask 0) |
| Patcher / verifier | `patcher/` | H |
| Offline flash tools (inspection, read comparison, backup-based image builder) | `tools/` | H; programmer behaviour **U** |
| Frozen candidate application image | not distributed (contains proprietary code) | hash recorded only |

Frozen hashes: see `COMPATIBILITY.md`.

## What nothing here proves

Boot on the instrument; USB enumeration at either speed; any command response from a real unit; display repaint after `#MODE,LIVE`; acquisition continuing during CDC; settings persistence; power-off behaviour; programmer/driver behaviour for selective sector erase; "stable" flash regions being immutable on a real unit.

## R10
Timebase/settings/apply_config reconstructed and verified offline; blocker: scope_update_timebase_params 0x8000745C (rate/depth derivation) unfinished. No physical validation.

## R11
Stock defaults derive a complete acquisition configuration (ARM-model verified). Open: trigger state machine 0x8001B314 (decoded, not implemented), unidentified FPGA regs 0x10/0x11/0x1A and front-end setup, SPI0 flash read, RMS/calibration. No physical validation.

## R12
Front end, timers, trigger machine (incl. roll) native and model-verified; app gated until front end applied. Open: waveform renderer, RMS/measurements, SPI0 flash read, panel scan, roll readout, calibration load. No physical validation.

*R18 (branch `v10-r18`, experimental): probe attenuation, battery model, generator ROM wave (local extraction); offline-verified only; `docs/V10_R18_REPORT.md`.*
*R19 (branch `v10-r19`, experimental): platform init, startup, memory layout, watchdog/latch/LRADC, lifecycle, offline app-image tool; offline-verified only, no boot claimed; `docs/V10_R19_REPORT.md`.*
*R17 (branch `v10-r17`, experimental): native signal generator (local, disabled by default), generator read-only USB status; offline-verified only; `docs/V10_R17_REPORT.md`.*
*R16 (branch `v10-r16`, experimental): native USB CDC + protocol + PC utility; offline-verified only; `docs/V10_R16_REPORT.md`, `collaboration/V10_R16_COLLABORATION_HANDOFF.md`.*

*R15 (branch `v10-r15`, experimental): core controls, stock measurement engines; `docs/V10_R15_REPORT.md`, `collaboration/V10_R15_COLLABORATION_HANDOFF.md`.*

## V10-R24
Branch v10-r24 (local, not pushed): see docs/V10_R24_REPORT.md. Native app 93,768 B; nothing hardware validated.

## V10-R25
Branch v10-r25 (local, not pushed): integrated native evaluation candidate; NOT HARDWARE VALIDATED, NOT AUTHORIZED FOR INSTALLATION. See docs/V10_R25_REPORT.md and docs/V10_NATIVE_EVALUATION_PLAN.md.
