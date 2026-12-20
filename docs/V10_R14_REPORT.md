# V10-R14 report — shared shift word, key scanning, interactive controls, nominal measurements

**EXPERIMENTAL — NOT PHYSICALLY VALIDATED.** Evidence tags: S stock fact, R reconstructed, H tested offline, I inference, U unknown.

## 1. Baseline and results
Baseline `v10-r13` @ `6a4b5e8` (33,284 B). Branch `v10-r14` (cumulative, never pushed): checkpoint 1 `817c6fa` (key scanner, ownership, controls), checkpoint 2 (nominal measurements), final commit (see `git log v10-r14`). `main` (`6461034d…`), tag `v10-developer-preview-r8.1` and the frozen R8.1 hashes are unchanged (re-verified). The Home Electronics Lab application was not involved.

## 2. Corrections to R13 (important)
- The measurement engine **is called**: its true entry is `0x80006AD4` (`push {r0-r3}` before the `0x80006AD8` push). Callers `bl 0x80006AD4` at `0x80017710`, `0x800177F8`, `0x80017908`, `0x80017A18` (channels A/B, two copies) in the measurement-update routine at `~0x80017600..0x80017AC0`. The R13 statement "unreferenced" was wrong (the scan targeted `0x80006AD8`). The caller passes `0x801EDB80`/`0x801EF6D8` (sample buffers), result structs `0x801F1230` (A) / `0x801F1298` (B), and copies the display record (`0x801B25C0`/`0x801B2A76`, `0x4AE` bytes) by value on the stack. Each channel then runs `0x800066C8` and `0x800061AC` on the same buffers/structs. These three engines are the active measurement path; flags in `[s+0x78]` (mask `0x1808`) gate stages.
- The calibration words are not post-ADC corrections; see section 6.

## 3. Shared PD17–PD19 shift word (S, H)
Interface: PD17 data, PD18 latch, PD19 clock (`0x80012934`, MSB first, 3 bytes, latch pulse). Shadow word `0x8009E2D8+8`. Writers/readers found by literal-pool search of every reference to `0x8009E2D8`/`0x8009E2E0` (10 sites) plus the callers of each writer:
| Bits | Owner (stock) | Native |
|---|---|---|
| 0..7 | key matrix column drive, `0x80012698` (walking zero; left 0 after each scan; scan only when any key line is high, `0x8000979C`) | `keypad.c` |
| 8..12 | CH-A field, `0x800125D0` (from `0x80008BA0`) | `frontend.c` |
| 13 | set from s[0x154] by `0x800124E8`, only when s[1] in 6..9 (tail-branch from `0x80018168`); cleared at init `0x800125A0` | cleared at init; modes 6..9 refused |
| 14, 15, 23 | **no writer anywhere in the image** (searched by literal pool; no other base-relative writers found) | never written (value assumed 0: I — absence of a writer does not prove the RAM start value, which is the zero-initialised image) |
| 16 | `0x80012914` from `0x80008BB8` (bit16 = s[2]!=1) | `fe_set_b16` |
| 17 | `0x80012678` from `0x8001384C`; also cleared by the CH-B writer (bic `0x3E0000`) | cleared by CH-B writer; separate writer not driven (gap) |
| 18..21 | CH-B field `0x80012624` | `frontend.c` |
| 22 | as bit 13 (s[0x155]) | as bit 13 |
Ownership: one `fe_state.word`; `kp_scan` modifies only bits 0..7, `fe_apply` only its fields, both through `fe_shift_out` in one cooperative context (no interrupt writer of PD was found; interrupt dependency U). Test: a scan between front-end applications leaves every non-key bit untouched. Bits 14/15/23, 17, settle timing (second timer `0x80182904`, machine `0x8001A1F0`) stay listed in `fe_gaps`; the gate in `app_frontend_apply` is unchanged and refuses modes 6..9. PD11/PD12/PE11 are inputs (pull-down) from `fe_init` (`0x80012520`).

## 4. Key scanning (S, R, H)
`kp_scan` (`0x80012698`), `kp_any` (`0x8000979C`), PE11 modifier (`0x800097C0`), `kp_step` (`0x80012764`), `kp_get_event` (`0x80010DD0`). Topology: 8 column lines (word bits 0..7, low-active walking zero) × 2 row inputs PD11 / PD12 → key code `8*(row-1)+step+2` = 2..17; PE11 adds `0x40`. Timing: state machine runs when timer `0x801828F8` (period 15,000 µs) expires; 10-unit delay (`0x8000A908`) per column. Press = event on release; held > 50 ticks → long press, event `|0x80`; in the s[1]==1, s[0x131]==0 state the keys 6, 8, 0x10, 0x11 auto-repeat every tick; 3-tick post-release lockout; first event after idle beeps (`0x80005F00`, not reconstructed → no sound). Simultaneous keys: the scan returns the first key found (lowest column, row 1 before row 2). Debounce: none beyond the 15 ms tick and the release lockout. Verified: 400 vectors of the stock state machine run in the ARM model (random PD/PE stimuli) equal the native module: 96,355 checks, 0 failures.

## 5. Key map (S where marked)
| Code | Stock behaviour (evidence) | Native use |
|---|---|---|
| 2 | menu toggle (`0x80005588`, s[0x131]) | menu toggle |
| 0x10 / 0x11 | menu next / previous item (wrap 0..5); in calibration mode CH-A gain +2/−2 (`0x8001C1A0`) | item next / previous |
| 6 / 8 | value adjust passed to the page handlers; calibration mode CH-B gain +2/−2 | value up / down |
| 9 | confirm/exit (calibration mode: save and leave) | closes the menu |
| 1 | calibration mode: reset gains to 1000; overlay toggle (`0x8001C2C0`) | unused |
| 3, 4, 5, 7, 0xA..0xF | referenced in page handlers (5 toggles a submenu in page 1); meaning unresolved | UNIDENTIFIED, ignored |
Physical button names/silkscreen are not in the firmware: unidentified. Long presses and PE11-modified codes are ignored natively.

## 6. Voltage conversion and calibration (S/I)
- Volts/div table `0x8002BD08` = 500, 1000, … 10,000,000 → **µV per division** (500 µV … 10 V; S). Derived value s[0x4C]/s[0x90]; per-code step = trunc(s[0x4C]/25) µV (`0x80006AD8` loop and R11 derivation use `/25`: 25 codes per division; S). Position: s[0x50]/s[0x94] (codes) × step → s[0x58]/s[0x98] µV (R11, S).
- Calibration consumers: `fe_offset_value` (R12-verified): DAC value (µV) = position µV × (100000/v or /q) × cal gain/1000 + cal offset[range]; the DAC register 0x13 = µV × 4096 / 3,300,000 (12 bit, 3.3 V). Hence **offset words are µV at the DAC (990,000 µV = 0.99 V bias), gain words are per-mille multipliers of the position term** (A: word 0x80 for positive, 0x88 negative; B: 0x84 / 0x8C). 1000 = ×1.000. These units are now supported by the data flow (S) rather than only inferred. The calibration therefore acts on the analogue bias DAC; no stock post-ADC gain/offset correction was found. The loader/saver/default/reset routines (`0x8001AEE8`, `0x8001B788`, `0x80013010`, `0x8001BBB0`) and the gain/offset calibration handlers (`0x8001C1A0`, `0x800080A8`, `0x80007F90`) are the only other consumers.
- Measurement classes implemented: (1) raw codes; (2) NOMINAL = stock default scale `(code−128)·trunc(vdiv/25)` µV, labelled "NOM … NOT VALIDATED"; (3) the same arithmetic with a plausible calibration record (identical numbers, because the record only changes the analogue bias; flagged by the SET/CAL line); (4) physically validated: none. Persistent calibration is never modified; no calibration procedure is implemented.

## 7. Controls and UI
Independent (not stock) menu of nine items navigated with the stock-evidenced keys: RUN/STOP (s[0]), TIMEBASE (s[0x14], 0..35), CHANNELS (s[2] 0/1), A/B RANGE (s[0x4A]/s[0x8C], 0..13), A/B POS (s[0x88]/s[0xC8], ±100 native bound), A/B coupling bit (s[0x74]/s[0xB4]==1). Every change is transactional: new values are derived (R11 chain), validated (timebase word, DAC values, session configuration) and only then committed; failure restores the previous image (`ctl_err`, tested). A commit marks the front end for re-application (`fe_ready=0`), restarts the trigger machine, clears the nominal measurements and increments `set_epoch`; a waveform from an earlier epoch is drawn grey with "RETAINED: OLD SETTINGS" and no measurements (tested); new captures carry the new epoch. SINGLE, trigger source/slope/mode/level, horizontal position and the stock menu pages are **not implemented** (field↔label mapping unresolved; see inventory). The renderer layout (R13) is native; the stock coordinate tables (`0x8002CBD2`/`0x8002CC7F`) and the measurement/menu panel routine around `0x80016368..0x80016B60` (labels Frq, PKPK, Mea:, AMP, RMS, Duty, T, T+, T-, MAX, MIN, TOP, Bas) were located, not reconstructed.

## 8. Measurements
Implemented independently (`meas_time.c`, 7,805 arithmetic checks): nominal min/max/pk-pk/average/RMS/AC-RMS of the CH-A capture; period and duty from mid-level crossings with hysteresis and interpolation, reported **in samples and per cent, not Hz**: the capture sample spacing is not verified (the derived rate s[0xD0] is an inference), so no frequency is shown. Stock engines `0x80006AD4/0x800066C8/0x800061AC` (soft-float tails, 64-bit divides) are located but not reconstructed; only the R9 accumulation loop is. Not provided: stock Frq, T+, T-, TOP, Bas, Dut- values.

## 9. Roll
Stock selects the display path by s[0xEF]/s[0xF4] (R11 derivation: R<15 → 2, R<300 → 1, R≤1500 → s[0xF4]=1, else both 0 → hardware envelope read-out `0x80011B34`), independent of roll. Native roll now follows that selection: envelope read-out only when both are 0; otherwise `WF_ERR_ROLLSRC` and no waveform (the ring fetch `0x8001331C`/`0x8001C42C` is not implemented). The FPGA transaction timing, ring progression and freshness of roll are still **I/experimental**; measurements are not computed in roll.

## 10. Flash read-only guarantee
Unchanged: only opcode `0x03`; no settings are saved; control changes live in RAM only (no call into the nor driver exists in the control path; `0x8001B708/0x8001B788` never reproduced).

## 11. Signal generator / USB preparation (findings only)
Main loop `0x8000E72C` (boot/USB mass-storage updater with `--usb connect--`) and the application loop `~0x80015740` use the same key chain; handler chain for application keys: `0x8001C1A0` (cal gain), `0x800080A8`, `0x80007F90`, `0x8001C48C`, `0x80005588` (menu), `0x8001C2C0`, `0x8002239C`, `0x80009F74`. Registers 0x10/0x11 and reg6 bit 2 remain unresolved; the 256-entry table was not examined. The beeper `0x80005F00` and the second key machine `0x8001A1F0` (state byte [3]) are open.

## 12. Verification and builds
All suites 0 failures: `hosttest`, `-r5`, `-r9` (929,951), `-r10`, `-r12` (56,451 / 23,670 / 24), `-r13` (1,692), `-r13wf` (2,864), `-r13app` (45), **`-r14key` (400 vectors, 96,355)**, **`-r14meas` (7,805)**, `arm_build hosttest-g3`. `make all undef-app`: no undefined symbols. `v10_app.bin` 37,364 B, SHA-256 `8e3b09c8254c2ff28f4442bf9253ed955f32cd09a8d51711128534820a1c7d9a`; `lcd_bringup.bin` `00fbd7c28235eca747ee7d5a31c5c06ab5aced7a5c5bf98755ab753790f58cdb` and `g3_ext_full.bin` `09262f5b4596…` unchanged. Offline equivalence is not physical behaviour.

## 13. Remaining hardware assumptions and validation needs
Key-line polarity and timing on the real panel, beeper, PD14/15/23/17 start values, settle time after relay switching, interrupt use of PD, sample-spacing for Hz, ADC full scale, DAC output units, envelope/roll FPGA behaviour, LCD stock layout, and everything listed in R13. Physical validation requires the instrument and separate authorisation.
