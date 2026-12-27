# FW-DEV-01 factory functionality coverage matrix

**Stock reference:** firmware **V2.0.5-III** (application body 648,160 B, SHA-256 `34ea72ac…be9a`, private input). **Hardware:** PCB **V10.1.1-III**. These are different identifiers: V2.0.5-III is the firmware version, V10.1.1-III is the board revision. (An earlier assignment text wrote the stock firmware as "V10.2.0.5-III"; no such identifier exists in this repository and none is used.)

**Baseline:** public `develop` @ `591746c` (R25-R1 behaviour) plus the FW-DEV-01 commits listed in `FW_DEV_01_HANDOFF.md`.
**Nothing here is physically validated.** "Offline verification" means static analysis, Unicorn/host equivalence or arithmetic tests; it never establishes behaviour on a real instrument. The column "Physical status" is therefore **not qualified** for every row, except where a row has nothing to qualify.

Classification (one per row): **reconstructed** (stock logic recovered and implemented, stock-equivalent where tested), **partial** (part of the stock function recovered), **missing** (stock function exists, no native code), **different** (native behaviour is intentionally not the stock behaviour), **unsupported** (deliberately refused, usually safety/persistence), **unresolved** (stock evidence insufficient to decide).
Evidence tags: S stock identified, R reconstructed, H host-tested/Unicorn-equal, I inference, U unknown.

Source documents: `V10_STOCK_FUNCTION_INVENTORY.md` (per-round detail), `V10_R25_REPORT.md`, `V10_R25_R1_AUDIT_REMEDIATION.md`, `V10_NATIVE_PROTOCOL.md`, and the source files named below.

## 1. Boot, platform, hardware init

| Function | Stock addresses / evidence | Native implementation | Class | Deviations | Remaining dependencies | Offline verification | Physical |
|---|---|---|---|---|---|---|---|
| Boot contract (header, entry, `.data` rules) | header `FF*8 .EXE … EXEC`; body at `0x80000000` (S) | `tools/make_app_image.py`, `start.S`, `v10_app.ld` | reconstructed | candidate header only; no `eGON.EXE` | boot0 behaviour, lock block per unit (U) | H (byte-identical header selftest) | not qualified |
| CPU clock, PLL | `0x80003254` | `platform.c` | reconstructed | none known | PLL lock timing (U) | H (Unicorn write sequence) | not qualified |
| MMU / caches | `0x8001D5DC` | `plat_mmu_table`, enable | reconstructed | I+D invalidated before enable | handover state (U) | H (hash of all 4096 entries) | not qualified |
| Exception vectors, stacks | stock vector copy to address 0 (S) | `start.S`, `platform.c` | reconstructed | handlers park without feeding the watchdog | – | H (logic) | not qualified |
| Timer, UART2 console | UART2 `uart_init(2,408 MHz,115200)` (S); TX pin U | `platform.c`, `uart` | reconstructed | MS* milestone text is native | which of PD13/PD14 is TX (U) | H | not qualified |
| Watchdog | enable `0x800047C4(0xB)`, feed key `0x14AF` (S) | `platform.c`, main-loop policy | different | feeds ≤1/s, never in fault, 5-recovery budget | timeout seconds (U) | H | not qualified |
| SPI0 NOR (settings/cal/records) | SPI0 divider 3 (S) | `nor_ro.c` (single command byte `0x03`) | different | read-only by construction (`make audit-ro`) | – | H + tool check | not qualified |
| SPI1 / FPGA link | `0x8001CA48`, `fpga_write_reg 0x80015468`, `fpga_read_reg 0x800153F4` | `f1c100s_spi.c`, `fpga_sample.c`, `board_fpga.c` | reconstructed | bounded waits (stock unbounded) | FPGA register meanings beyond table in `FPGA_PROTOCOL.md` (U) | H (frame equivalence) | not qualified |
| LCD init + pixel path | init `0x80014EEC` (81 events), window `0x80015194` | `lcd_ctrl.c`, `board_lcd.c`; stock-derived table local only | reconstructed | no DRAM framebuffer (stock keeps one at `0x80183110`) | controller part number (U) | H (81 events equal) | not qualified |
| Backlight PWM / PE6 | PF5 PWM1 `0x8001AC40`; PE6 `0x8001A17C` | `platform.c` | partial | PE6 role unproven (latch?); release gated by `V10_SHUTDOWN_ENABLE` | PE6, PWM polarity (U) | H | not qualified |

## 2. Controls, menu, key handling

| Function | Stock | Native | Class | Deviations | Dependencies | Offline | Physical |
|---|---|---|---|---|---|---|---|
| Key scanning and events | `0x80012698`, `0x80012764`, `0x80010DD0` (shift chain PD17–19, rows PD11/12, PE11 modifier) | `keypad.c` | reconstructed | – | physical key↔label mapping (observations in `V10_PHYSICAL_KEY_OBSERVATIONS.md`) | H (400 vectors) | not qualified |
| Main scope keys (RUN/STOP 0xF, SINGLE 3, CH select 5, long-5 0x85) | `0x80013520` | `ctl_keys.c` | reconstructed | – | – | H (500 vectors) | not qualified |
| Key 9 (`s[0x130]` toggle) | `0x80013520` case 9 | `ctl_main_key` case 9 exists, **not wired** in `app_key_event` | unresolved | consumer of `s[0x130]` unknown | consumer routine | H (toggle only) | not qualified |
| Timebase / V-per-div / position / coupling / probe / trigger keys | `0x80014280`, `0x80013BA0`, `0x8001C48C` | `app_ctl_adjust` | reconstructed | key labels unproven; probe display-only as in stock | physical labels | H | not qualified |
| Horizontal position (`s[0x20]` / `s[0x28]`) | key handler `0x8001425C` (logical keys 6/8), **Unicorn-equal on 333 cases (251 RUN, 82 STOP, 0 mismatches, FW-DEV-02)**: step `s[0x18]*1000/10` ps (`/25` when `s[0x140]==1`); RUN key 8 `s[0x20] +=`, key 6 `-=`; STOP inverted on `s[0x28]`; clamp `±((s[8]−100)/2)·(1e12/s[0xD0])` ps with popup | `CTL_H_POS` (menu / `#HPOS`); `nav_stop` for STOP | reconstructed (RUN, STOP on the max/min ring-read path); native control path | STOP with `s[0xEF]!=0`, `s[0xF4]!=0` or roll: refused (data path not established) | physical keys for logical codes 6/8 | H (`test_r25_nav_host`, `test_r23_app_host`) + U (emulator-vs-model, local vectors only) | not qualified |
| Zoom entry/exit | key `0x8D`, `0x8002239C` | `zoom_auto.c`, `app_zoom_key` | reconstructed | – | physical label of 0x8D | H (Unicorn-equal) | not qualified |
| **Zoom pan (`s[0x148]`)** | key handler `0x8001425C`, keys 6/8; **Unicorn-equal on 793 cases, 0 mismatches (FW-DEV-02)**: step `floor(((tz·1000) mod 2^32)/10)` (`/25` when `s[0x140]==1`), tz = low 32 bits of timebase table entry `s[0x144]`; key 6 `+=`, key 8 `-=`; clamp `±((mirror−tz) mod 2^32)·6000` with popup; RUN and STOP identical, no other state changes | `zoom_pan`, `CTL_ZPAN`, `#ZPAN`; STOP rebuilds the second view from the retained ring without arming | reconstructed (RUN, STOP on the ring-read path) | native control path; STOP with a resampled/normal-sample zoom source is gated | physical pan keys | H + U | not qualified |
| Menu (six stock pages) | `0x80005588`, handlers `0x80017E40`, `0x800188D8/9AC`, `0x80019304`, `0x8001800C`, `0x80017CB4`, `0x80018B34` | independent 19-item menu (now incl. "Z PAN*") | different | page contents not decoded | decode of stock page bodies | H (logic) | not qualified |
| System / reset menu, overclock label | `Reset` `0x8001BBB0`, `0x80017E1C` | none | missing | – | persistent writes forbidden | – | – |
| Amplitude cycle handler | `0x80018F38` | none | unresolved | – | analysis | – | – |

## 3. Acquisition

| Function | Stock | Native | Class | Deviations | Dependencies | Offline | Physical |
|---|---|---|---|---|---|---|---|
| Acquisition state machine (RUN/STOP/SINGLE, AUTO/NORMAL trigger) | `0x8001B314` | `acq_session.c`, `acq_trig.c` | reconstructed | fault/recovery policy native | FPGA timing | H | not qualified |
| Timebase/range tables, sampling-parameter derivation | `0x8002BBE8`, `0x8002BD08`, `0x800070F8` | `acq_derive.c` | reconstructed | out-of-range index refused | – | H (Unicorn chain) | not qualified |
| Trigger level / position / slope | s[0x40..0x43], s[0x48] | `acq_trig.c`, `acq_write_trigger` | reconstructed | – | reg 0x05 semantics (I) | H | not qualified |
| Roll acquisition | `0x8001747C` plan, ring read | `acq_plan.c`, `roll_service` | reconstructed | long-timebase behaviour | timing (U) | H | not qualified |
| Fast-timebase interpolation | `0x8001331C`, `0x80010720`, `0x800064E0` | `fast_interp.c` | reconstructed | coefficient table local only; raw not exported | accuracy (U) | H (Unicorn-equal) | not qualified |
| Normal-sample column source | `0x8001C42C` | `norm_src.c` | reconstructed | – | unit/ref clock (U) | H | not qualified |
| Envelope path `s[0xEF]==1` for non-fast display | worker `0x800176B4` | measurements only on resampled buffer | partial | – | stock display path | H (partial) | not qualified |
| Front-end bits 14/15/17/23, `s[1]` modes 6..9 | `0x800124E8` | refused | unsupported | gated | meaning (U) | – | – |
| Bandwidth limit `CH1_20M`/`CH2_20M` | labels `0x800187D4` | gated | unsupported | – | modes 6..9 | – | – |
| AUTO setup | `0x8000577C`, `0x80008568`, `0x80008F6C`, `0x80008D90`, `0x80008430` | `auto_setup.c`, `app` | reconstructed | non-blocking; fails closed; local only | stock time behaviour (H) | H (Unicorn stage engine) | not qualified |
| Retained capture while stopped (display-only redraw, stale marking) | STOP redraw `0x800121F4` path | app-owned retained record, epoch | partial | marks `RETAINED: OLD SETTINGS` | stock **re-read from the FPGA ring** while stopped not established | H (tests O) | not qualified |
| Capture freshness / readiness | none polled in V10 reader (S) | `acq_session` completion via FPGA | unresolved | – | community item 3 | – | – |

## 4. Display, zoom, navigation

| Function | Stock | Native | Class | Deviations | Dependencies | Offline | Physical |
|---|---|---|---|---|---|---|---|
| Column pipeline (max/min, spike filter, row conversion) | `0x80007DF8`, `0x80011B34`, `0x8001237C`, `0x8001204C` | `wf.c` | reconstructed | flat-line animation not reproduced | – | H (Unicorn-equal) | not qualified |
| LCD drawing / graticule | stock drawing routines | `gfx.c`, `app_view.c` native layout (12×8 div, 300 col) | different | native layout; stock mapping not recovered | stock coordinates | H (layout arithmetic) | not qualified |
| Zoom second view | builder `0x80022278` | `build_zoom` (envelope/resampled/normal-sample sources) | reconstructed | source variants refused when not reconstructed (`APP_ERR_ZOOMSRC`) | stopped rebuild from ring (U) | H | not qualified |
| Zoom window indicator | `0x8002217C` (shades outside) | two edge lines | different | native drawing | – | H (arithmetic) | not qualified |
| Stopped-waveform pan/zoom navigation | stock pan keys unresolved | **pan available in RUN only**; STOP **refused** | partial | STOP refused: stock ring re-read unproven | evidence for stopped re-read | H | not qualified |
| Saved-waveform / image viewing | `Image view`, `Stop=`, `Exit` (`0x80012E38`) | read-only viewer: `saved_rec.c`, USB `#REC`; "SAVED RECORD … NOT LIVE" | partial | no local key navigation (stock dispatch not decoded) | stock key dispatch | H (15 checks) | not qualified |
| Cursors | no stock label or handler found | `cursor.c` (**FW-DEV-02, independent native design**) | native (category B) | **not invented** | any stock evidence | – | – |
| Math, FFT, reference waveforms | no stock label found | none | unresolved | **not invented** | any stock evidence | – | – |

## 5. Measurements

| Function | Stock | Native | Class | Deviations | Dependencies | Offline | Physical |
|---|---|---|---|---|---|---|---|
| Voltage statistics (PKPK, MAX, MIN, AVG, RMS) | `0x80006AD4` | `meas_stock.c` | reconstructed | – (inconsistent gain divisors are **stock** facts, see `FW_DEV_01_CALIBRATION_INVESTIGATION.md`) | calibration meaning (U) | H (215,003 checks) | not qualified |
| TOP / BASE | `0x800061AC` | `meas_stock_topbase` | reconstructed | – | – | H | not qualified |
| Edge / period / frequency / duty | `0x800066C8` | `meas_stock_freq` | reconstructed | `g14` geometry inferred (`~` shown) | timing (U) | H | not qualified |
| Fallback nominal readout (when stock engines inactive) | none (native-only) | `meas_nominal_pos` (**FW-DEV-01**: now ground-referred) | different | nominal; no gain, no probe | – | H (17,451 checks) | not qualified |
| Hardware frequency counter | `0x8000F3F0` | `freq_cnt.c` | reconstructed | raw count/gate only | unit/reference clock (U) | H | not qualified |
| Probe attenuation | formatter `0x8001A600` (display-only ×10/×100) | `pmul` display | reconstructed | measurements and exports stay ADC-referred | – | H | not qualified |
| Cursor readouts | none | `draw_cursor_text`, `#CUR?` (nominal geometry values) | native (category B/C) | – | – | – | – |

## 6. Calibration, settings, records, persistence

| Function | Stock | Native | Class | Deviations | Dependencies | Offline | Physical |
|---|---|---|---|---|---|---|---|
| Calibration load (flash `0x2B1000`, 0x8E B) | `0x8001AEE8` | `nvm_cal.c` (read-only) | reconstructed | – | calibration record contents (per unit, private) | H | not qualified |
| Calibration modes (gain, AC gain, DC offset, factory) | handlers `0x8001C1A0`, `0x800080A8`, `0x80007F90` | none | unsupported | no writes | flash writes forbidden | – | – |
| Settings load (flash `0x2B0000`, 0x159 B) | `0x8001ADDC` | `acq_settings_load`, read-only | reconstructed | – | – | H | not qualified |
| Settings / calibration / image **writes** | stock flash writers | none | unsupported | read-only audit tool | – | tool | – |
| Saved record index / slots | index `0x2F2000`, slots `0x2F3000+n*0x800` | `saved_rec.c` (parse), `#REC` | reconstructed (read) | save/delete missing | writes forbidden | H | not qualified |
| Reset-to-defaults | `0x8001BBB0` | defaults in RAM only | different | no persistence | – | H | not qualified |

## 7. Signal generator, power, USB, update

| Function | Stock | Native | Class | Deviations | Dependencies | Offline | Physical |
|---|---|---|---|---|---|---|---|
| Signal generator | `0x8000FCFC`, `0x8000FD68`, `0x8000FDBC`, `0x80021AC0` | `gen.c`, `app_gen.c` | reconstructed | output disabled at init; remote enable denied; waveform subset | FPGA regs 0x10/0x11 meaning (I) | H | not qualified |
| Battery / LRADC | init `0x80014BC0`, sample `0x80019E7C` | `power.c` | reconstructed | 3-sample debounce; no shutdown action | mapping (U), alternate map `s[0x141]` | H | not qualified |
| Power key | `0x8001A1E4` | `pwrkey.c` (events only) | partial | shutdown request recorded, never executed | PE6 role (U) | H (4,000 cases) | not qualified |
| Physical shutdown | `0x8001B708`, `0x8001D6F4`, `0x80015208` | disabled (`V10_SHUTDOWN_ENABLE` off) | unsupported | latch never released | PE6 | – | – |
| USB device (CDC) | controller init `0x8001FE88`…, ISR `0x800204A8` | polled MUSB driver `usb_musb.c`, `usb_cdc.c`, protocol `dso_proto.c` | different | CDC instrument protocol, no mass storage; VID/PID restriction unresolved | enumeration (U) | H | not qualified |
| USB mass storage (USBC/USBS) | stock main loop `0x8000E72C` | none | missing | – | flash/filesystem writes | – | – |
| Remote `#KEY`, AUTO, generator enable | none (stock has no remote) | denied | unsupported | – | – | – | – |
| Firmware upgrade / recovery | `Upgrade successful!` path | none (never to be reconstructed) | unsupported | – | – | – | – |
| SD/MMC | strings only | none | missing | – | – | – | – |
| Added by FW-DEV-01: USB `#ZPAN,+` or `#ZPAN,-` | – | `dso_proto.c`, `app_usb_ctl` | different (additive, PROTO=2) | – | – | H (`#CAPS` lists ZPAN) | not qualified |

## 8. Summary counts (this matrix, rows with one class)
reconstructed 30 · partial 7 · different 10 · unsupported 7 · missing 3 · unresolved 6 (63 rows). A row's class is the lowest common denominator of its sub-behaviours.

## 9. What changed relative to R25-R1 (FW-DEV-01 and FW-DEV-02)
0. **FW-DEV-02:** horizontal position and zoom pan are now Unicorn-equal to the stock handler (step, direction, clamp, popup); STOP navigation implemented on the max/min ring-read path; native cursors; native measurement interface and `#MEASX`; menu grew to 23 items (`CUR SHOW`, `CUR SEL`, `CUR MOVE`, `CUR CH`). Counts in the first line of this section refer to FW-DEV-01; the rows above are updated in place.
1. Zoom pan added (row "Zoom pan", partial; stopped navigation still blocked by missing stock evidence).
2. Fallback nominal voltage readout now referred to ground (row "Fallback nominal readout").
3. Menu grew from 18 to 19 items (`Z PAN*`); USB `#CAPS` lists `ZPAN`.
Everything else is unchanged and the frozen R25-R1 baseline images are not modified.

## 10. FW-DEV-03 additions (native, additive; no stock counterpart unless stated)

| Function | Stock | Native | Class | Deviations | Dependencies | Offline | Physical |
|---|---|---|---|---|---|---|---|
| Retained raw capture across STOP/SINGLE/CH-select | stock keeps the display record + ring; no CPU-side `rec` concept | `ctl_commit` retention rule, `rec.seq` identity | different (native design) | `rec` restored only if the epoch is unchanged and buffer-defining fields are identical | session ownership | H (`hosttest-r25-nav`) | not qualified |
| Stopped navigation on resampled / normal-sample / roll / Limit sources | worker `0x8001747C` re-reads in RUN and STOP | **refused with reason** (`NAVAIL=`, `app_nav_state`) | unsupported | blocked: `s[0x38]` STOP derivation and fast-fetch geometry not Unicorn-verified | FW-DEV-04 | H (availability) | – |
| Timing-validity contract (`dsp_timing`) | none | `dsp.c` | native | nominal only (`calibrated` never set); decimated records unscaled | `s[0xD0]`, `rec.param` (U) | H | not qualified |
| Math channels A+B, A−B, B−A, A×B, A÷B | none | `dsp.c`, `app_dsp.c`, menu, `#MATH?` | native | raw record only; tip-referred nominal volts; own 20 px/div scale | both channels, equal capture/length/timing | H, A (ARM bit-equal) | not qualified |
| FFT 256/512/1024, rect/Hann, DC keep/remove | none | `dsp.c`, spectrum view, `#FFT?` | native | fixed-point (max error 4.1/256 code), first N samples, no scalloping correction; frequency only for undecimated nominal timing | raw record ≥ 256 samples | H, A | not qualified |
| Stack scratch relocation, `wf_rows` copy-free | – | `app.c`, `wf.c` | implementation | bit-identical (20,000-case differential) | single-threaded polling | H | – |
Added counts: 6 rows (1 unsupported-with-reason, 5 native/different). Totals of §8 unchanged for stock-correspondent rows.
