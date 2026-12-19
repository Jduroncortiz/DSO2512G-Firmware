# Open technical questions (prioritised)

**NOT PHYSICALLY VALIDATED.** Each item: evidence we have, what is uncertain, where to look. Observations from a real PCB V10.1.1-III are the most valuable contribution; please tag results HW only if you observed them.

| # | Topic | Concrete question | Evidence so far | Remaining uncertainty | Where to look |
|---|---|---|---|---|---|
| 1 | Reliable recovery/programming | Which programmer/driver/software can erase and program *selected* 4 KiB sectors of an in-circuit W25Q32JV while the F1C100s is held in reset, and read the whole chip back identically ×3? | Operator-reported ID reads, powering from instrument supply, 1 kΩ reset hold | Selective erase tooling; POWER-hold/reset-hold duration; any restoration demonstration | `docs/HARDWARE_RECOVERY.md`, `docs/recovery/`, `tools/` |
| 2 | Hardware validation of the extension | Does R8.1 boot, enumerate (FS and HS), answer `#VER`, and does `#MODE,LIVE` repaint the UI, keep CDC alive, resume acquisition and keep settings saving? | Host tests only | Everything physical | `docs/history/HW_EVALUATION_R8.md`, `V10_R8_REPORT.md` §2 |
| 3 | Capture-freshness detection | Is there a completion/ready indication (FPGA reg 0x0F, a counter, a RAM flag) that proves a new capture finished before the worker copies the buffer? | Worker has no wait; V9 polled reg 0x0F, V10 sample reader does not | Freshness semantics; whether stock cadence guarantees it | `docs/ACQUISITION_PIPELINE.md`, `gen3_wav3.c`, worker 0x8001747C |
| 4 | Physical channel mapping | Which BNC/ADC produces buffer 0 and buffer 1, and are samples interleaved in FPGA memory? | Order of reads; reg 0x02 bit 3 / reg 0x03 shift for CH-B | Mapping; ADC code format beyond "128 = zero" | `docs/FPGA_PROTOCOL.md`, `v10_firmware/.../fpga_sample.c` |
| 5 | Sample timing | How do timebase setting, `param` (reg 0x16), `[0x8009E350+0x18]` and decimation relate to sample rate? | acq_plan arithmetic; V9 findings | Units, true sample rate, timebase table | `acq_plan.c`, `single_investigation/` |
| 6 | Acquisition processing and calibration | How do calibration records (flash 0x2B1000, reader 0x8001AEE8) and gain/offset convert counts to volts? | Record size/location; stats routine offset-binary reading | Record format, per-range factors | `docs/history/FLASH_LAYOUT.md`, stock 0x80006AD4 |
| 7 | FPGA register identification | Meaning of reg 0x05, 0x07, 0x13 and 0x16, and a register that identifies the FPGA/bitstream version | Hand analysis; V9 naming | No ID register found | `docs/FPGA_PROTOCOL.md`, `reconstructed_firmware/maps/v10_function_register.json` |
| 8 | Trigger behaviour | Trigger position/level encoding and relation to the capture start address | reg 0x05 candidate; ring start arithmetic | Pre-trigger semantics | `ACQUISITION_PIPELINE.md` |
| 9 | LCD controller details | Controller part, the "A4 parameter count" discrepancy in the 81-event init, backlight polarity (PF5 PWM) | Init sequence extracted from stock; independent match with community R02 events | Part number; parameter count | `v10_firmware/shared_f1c100s/src/lcd_init_seq.c`, `docs/history/V10_R5_FINDINGS.md` §7 |
| 10 | Power management | Power-key handler, PE6 role (latch? backlight enable?), PE11 role, shutdown sequence, upper 16 bits of the 24-bit shift chain | Static call paths; PE6 high in normal run; PE11 adds 0x40 to key codes | Whether PE6 is the power latch; shutdown | `v10_firmware/docs/POWER_AND_BUTTONS.md` |
| 11 | USB interoperability | Host enumeration behaviour with the FS descriptor correction; behaviour when hosts ignore IN tokens; CDC line-coding side effects; direct CDC entry skipping the FAT/export helpers | Static audit, host tests | Real hosts (Windows/Linux/macOS) | `docs/USB_ARCHITECTURE.md`, `history/USB_AUDIT.md` |
| 12 | Hardware revision compatibility | Does the extension's hook layout apply to other Gen-III builds (V2.0.1-III, 2.0.3-III) or PCB variants? | Byte-identical FPGA/watchdog routines across 2.0.1/2.0.3/2.0.5 | Other builds' addresses | `docs/history/SUPPORTED_FIRMWARE.md`, `patcher/supported_bodies.json` |
| 13 | UART diagnostics | Which of PD13/PD14 is UART2 TX; does the banner repeat (restart loop)? | Receive-only procedure written | No capture | `docs/history/UART_DIAGNOSTICS.md` |
| 14 | Unidentified stock regions | The ~150 KB high-entropy tail blob (FPGA payload?), header field +0x0C, what is read at 0x81000000 | Observed only | Identity | `docs/history/ACQUISITION_AND_CORRUPTION.md` |

Contribution etiquette: `CONTRIBUTING.md`.

*Note:* whether CH341B/AsProgrammer can program selected sectors in-circuit has not been established; reports from anyone who has tested a specific programmer/software/driver combination are welcome.
