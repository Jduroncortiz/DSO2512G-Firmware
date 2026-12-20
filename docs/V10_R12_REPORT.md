# V10-R12 report — front end, software timers, trigger state machine, readiness gate

Status: **implementation + offline verification only. NOT hardware validated; nothing was executed on the instrument.**
Baseline `v10-r11` @ `4f271c4`. Result: branch `v10-r12` (local, not pushed); checkpoints `70df51e` (recovery checkpoint of the interrupted session), `3118011`, `05b7144`, plus the final report commit. `main` (6461034) and tag `v10-developer-preview-r8.1` unchanged; frozen R8.1 hashes verified.

## 0. Recovery
The scratch clone survived the interruption (branch `v10-r12`, HEAD `4f271c4`). Untracked: `frontend.{h,c}`, `acq_trig.{h,c}`, `emu_diff_r12*.py`, `test_r12*_host.c`, both vector files, the default-calibration reference. Of the tracked-file edits (`app.h`, `app.c`, `main.c`, `app_view.c`, `Makefile`) **none had landed** (the call that applied them was the one that timed out); they were redone from the same design. Everything recovered was committed first as an explicitly labelled interrupted-development checkpoint (70df51e) and transferred to the local repository.

## 1. Reconstructed (evidence = stock disassembly + execution of the stock routine in the ARM model)
| Stock | Native | Result |
|---|---|---|
| 0x800209CC gain flags (volts/div word, divide by **50**, not 100) | `fe_gain_flags` | 600 vectors |
| 0x800125D0/0x80012624/0x80012914 shift-word packing | `fe_pack_a/b`, `fe_set_b16` | 650 vectors |
| 0x80012934 24-bit shift-out on PD (data PD17, latch PD18, clock PD19) | `fe_shift_out` | 100 vectors, exact PD write sequence |
| 0x80012520 GPIO init | `fe_init` | 40 vectors |
| 0x80008BA0/0x800095FC + 0x80008910/0x80009368 + 0x8000F9BC (channel apply, offset DAC reg 0x13 = A \| B<<12, 12-bit, 3.3e6 scale) | `fe_apply`, `fe_offset_value`, `fe_dac_word` | 600 whole-routine vectors + 1100 |
| stock default calibration (offsets 990000, gains 1000, trim 0) | `fe_cal_defaults` | compared with the arrays produced by the stock default init |
| 0x80003E0C/0x80001960/0x8001D95C timers | `acq_timer_*` | `{start, 3*us}`; 3 MHz **down** counter (timer 1, current value 0x01C20C28); expiry when `start-now >= ticks`, restarts the timer; wraparound unit-tested |
| 0x8001BFE4 signal-present update, 0x8001B314 states 0-3 | `acq_trig_tick` | 300 scenarios, 4200 ticks (armed 156, triggered 128, forced 462, stopped 66, **roll steps 440**), 0 mismatches over image, register reads/writes, flags and shadows |
| float helpers (0x80023570 u32→f, 0x800232B8 fdiv, 0x800237CC rsub, 0x80023918 sub, 0x8002361C mul, 0x80023518 s64→f, 0x800234E0 s32→f, 0x8002348C f→u32, 0x80023448 f→s32) | in `acq_trig.c` | identified by model probes and the roll vectors |

Trigger semantics (from stock): s[0]: 0 STOP, 1 RUN, 2 SINGLE. State 0 arms (apply_config 0x8000F900 each time), sets the fill timer = pre-trigger depth × 2e6 (timebase < 100 µs) or ×1.2e6 / sample rate; state 1 after the fill timer starts the capture (reg1=0x40) and sets the timeout timer (5 ms after a refresh or when s[1]==5, else 500 ms with a signal present, 200 ms without); state 2 polls reg 0x0F bit0; on trigger it stores the position in s[0x44], toggles reg2 bit7, and in SINGLE returns the mode to STOP (capture retained). `s[0x41]==0`: timeout forces a trigger (reg1=0x80), except in SINGLE; `s[0x41]!=0`: never forced. The names AUTO/NORMAL for `s[0x41]` are by behaviour only; UI strings were not located.

## 2. Registers / hardware (provisional items are marked)
* **PD17-19 chain**: shared with the front-panel scan (0x80012698). The per-channel fields (coupling, a ">200000" bit, three flags from volts/div) look like input relay control (**inference**); not proven. Word bits 0-7, 13-15, 22, 23 are not driven by the native code (stock clears 13 and 22 at init only).
* **Reg 0x13**: vertical-offset DACs (evidence: only writer 0x8000F9BC, fed from the offset calculation). **Reg 0x1A**: value = signed calibration byte at RAM 0x801F1378 when s[2]==0 and s[1]!=5, else 0 (default 0); semantics unknown; written on gate opening exactly as the stock refresh tail does.
* **Regs 0x10/0x11, reg 6 bits 1/2**: 0x8000FCFC writes reg 0x10 = round(s[0x100]·2^28/1.25e9) and reg 0x11 = ·2^28/1000 of s[0xFC]; 0x8000FD68 loads 256 halfwords through reg 0x10 under reg 6 bit 2. Interpretation as a built-in signal source is **provisional (I)**. Not written. They are not on the acquisition path (the capture state machine and register programming never read them); omitted safely **as far as evidence goes**. Reg 0x11 is also the link-test scratch word.
* **Settle**: stock timers 0x801828F8/0x80182904 (15 ms) belong to the panel scan state machine 0x80012760, not to a proven relay settle requirement; not reconstructed.
* **Calibration**: arrays at 0x801F1300 are filled from flash 0x2B1000 in stock; native uses the stock default constants only (offset 990000 → DAC code ≈ 0x4CC, gain ×1.000). These are **not** instrument-specific calibration; every reading is uncalibrated.

## 3. Application and gate
`app_load_settings` → RUN with `use_trig`; `app_step` runs the gate: with no board hooks (`app_set_hw`) it returns `APP_ERR_GATED` without any register traffic; otherwise the front end is applied (`fe_init`, reg 0x1A, CH-A, CH-B when s[2]==1) **before** the state machine ticks. `fe_gaps` lists what is not covered (word bits, settle, calibration, signal source, roll readout). The gate is a readiness gate, not a safety guarantee: unresolved bits stay at zero. Samples are read by the R9 session only after the state machine reports a trigger; publication requires every transfer to succeed (tested: failed transfer → nothing published, FAULT). Roll mode: stock state machine reconstructed and verified, window/position follow stock, **no roll sample readout is published** (readout path unreconstructed). Out-of-range roll float values give `ACQ_TRIG_ERR_ROLL` (explicit, not a fault). SINGLE retains the capture. Earlier test expectations changed only where the stock code demonstrably requires it (R9: the reg1=1 init write, R11).

## 4. Not done in this revision (blockers / next)
* **Waveform rendering** (0x80007DF8 min/max decimation, window mapping): not started; the view still draws raw codes with the R11 horizontal scale label.
* **Measurements / RMS** (0x80006AD8–0x800070F8: ~1.6 KB, six stack-passed arguments, constant 0x3F2, 64-bit accumulations of (code-128)·(s[0x90]/50) minus an offset): analysis begun, not reconstructed. Raw min/max/sum remain raw codes.
* **Read-only SPI0 flash read**: not implemented (analysis from R11 stands: 0x80020C50, cmd 0x03 + 24-bit address; SPI0 init undecoded). Note: the stock helper 0x80020AA8 issues command **0x20 (sector erase)**; it must never be reproduced.
* Panel scan 0x80012698/0x80012760, roll readout, calibration load.

## 5. Build and verification
`make all undef-app` (GCC 14.2.1, -Werror): `v10_app.bin` 27,848 B, SHA-256 `a4f48f29600e858c0fec41cd9388694248f73de54430d7b1b90c0fb6dd4872c1`; no undefined symbols. `lcd_bringup.bin` `00fbd7c2…8cdb` and `g3_ext_full.bin` `09262f5b…` unchanged. Suites passing: hosttest, -r5, -r9 (929,951 checks), -r10 (R10/R11 vectors), -r12 (front end 56,451 checks; trigger machine 23,670 checks; app 24 checks), gen3. Vector regeneration: `tests/emu_diff_r12.py`, `tests/emu_diff_r12_trig.py` (need the stock body).

## 6. Physical validation required
All register values and timings are model equivalence only: shift chain electrical behaviour and bit meanings, DAC codes and offsets with real calibration, reg 0x1A effect, timer rates (3 MHz derivation), trigger/status bit meanings, behaviour with unidentified word bits at zero, roll readout. Nothing was flashed or executed on the instrument.
