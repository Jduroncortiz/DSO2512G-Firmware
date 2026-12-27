# V9 / V10 comparative architecture findings

**Scope and limits.** Compares what this repository already holds about the V9 generation (MOD V8/V9x, stock V1.3.0C, PCB V9.14/9.15; community work by skysurf, H1BAN, Tim Schuerewegen) with the native V10 firmware (PCB V10.1.1-III, stock V2.0.5-III). **Inputs reviewed:** only documents and evidence already in this repository (`HARDWARE_ARCHITECTURE.md`, `FPGA_PROTOCOL.md`, `ACQUISITION_PIPELINE.md`, `history/UPSTREAM_R05_R12.md`, `history/UPSTREAM_SKYSURF_R04.md`, `history/GEN3_MAPPING.md`, `single_investigation/`, `LICENSES_AND_PROVENANCE.md`). **No third-party repository or source was accessed in this assignment, nothing was imported, nothing is merged.** No V9 hardware claim is made. Evidence tags: S stock-verified, C community/third-party evidence (unverified by us), I inference, U unknown.

## 1. Hardware-level differences that force separation

| Area | V9 (V9.14/9.15, stock V1.3.0C) | V10 (V10.1.1-III, stock V2.0.5-III) | Evidence |
|---|---|---|---|
| LCD pins | PD1–8 data, PD18/PD19/PD21 control (mask `0x2C01FE`) | PD0–7 data, PD8 WR, PD9 RS, PD10 CS (mask `0x7FF`) | C (skysurf R02) / S |
| LCD init events | 81 events | the same 81 events | S+C: data equality only |
| Front-panel shift chain | PD9/PD10/PD11 | PD17 data, PD18 latch, PD19 clock | S/C |
| FPGA link | parallel register access (R11/R12 analysis) | SPI1 `0x01C06000`, PE7–PE10 | C / S |
| FPGA read endianness | little-endian | big-endian | C (skysurf R11) / S |
| Sample readout | 1000-byte blocks, **0x7D0 address increment, 0x1800 wrap, reg 0x0F readiness poll** | 1000-byte blocks, timed delays only; **none** of the three found | C / S (`FPGA_PROTOCOL.md`) |
| Flash | PUYA P25Q32SH (photo evidence) | W25Q32JV (operator ID reads) | C / operator |
| Power | V9 four-state power handling (skysurf R07) | PE6/PE11, role unresolved | C / U |
| Settings base | sysParm `0x8019D7A8` | sysParm `0x801B1FB8` | S |
| SoC, boot | F1C100s, boot0 + app at `0x30000` (same family) | same | S |

None of these differences can be bridged by a compile-time switch without changing semantics (the FPGA readiness and endianness alone change the acquisition driver). They stay **board/transport layer**.

## 2. Components assessed for sharing

| Component | V10 native location | V9 relation | Verdict | Conditions |
|---|---|---|---|---|
| F1C100s peripheral drivers (PIO, UART2, timer1, SPI engine, CCU, watchdog, LRADC, MUSB) | `shared_f1c100s/` | same SoC; stock V1.3.0C would use the same peripherals; roles differ by pins | **shareable** (already layered) | V9 board file supplies pins; SPI engine already parametrised (`f1c_spi_t`) |
| LCD command layer and init sequence | `lcd_ctrl.c` + local stock-derived table | 81 events equal V9/V10 (data equality, C) | **shareable above the pin backend** | the `lcd_backend` struct (`cmd`, `data`, `pixels_*`) is the seam; V9 supplies its own backend |
| Graphics (RGB565 text, lines, rectangles) | `gfx.c` | hardware independent | **shareable** | only needs an `lcd_backend` |
| Settings model (sysParm block and derivation of timebase/vertical/window) | `acq_settings.c`, `acq_derive.c` | skysurf's static analysis finds the same struct with identical offsets for the compared fields (SINGLE report: offsets `0x58/0x98`, `0x80/0xC0`, `0x00`…); derivation routines V9 `0x80006D30` / V10 `0x800070F8` | **likely shareable, needs V9 verification** | per-field check for the V9 table values (V9 voltage/time tables, clock constants) |
| Measurement engines | `meas_stock.c`, `meas_acc.c` | the amplitude/mean body is described as **byte-identical selector code** in V9 `0x80006710` and V10 `0x80006AD8` (C, skysurf/H1BAN static analysis) | **likely shareable** (algorithms are stock lineage, not board code) | V9 gain divisors 1010/970 and dead-bands unverified; the F1/F2/F3 properties in `FW_DEV_01_CALIBRATION_INVESTIGATION.md` would then apply to V9 too |
| Acquisition state machine | `acq_session.c`, `acq_trig.c`, `acq_plan.c` | V9 `0x800198A0` vs V10 `0x8001B314`, same 0→2→0 SINGLE state progression | **shareable behind an FPGA-transport interface** | readiness semantics differ (V9 polls reg 0x0F); needs `ready()` in the transport |
| FPGA transport | `board_fpga.c`, `fpga_sample.c`, `struct fpga_ops` | parallel/LE, readiness poll | **not shareable**; **the interface is** | `struct fpga_ops` (`reg_write`, `reg_read`, burst) is already the seam. A V9 backend would implement the same ops plus a readiness hook |
| Calibration interface | `nvm_cal.c`, `fe_cal_*`, read-only | V9 record layout unknown | **interface only** | keep the "read-only, validated, defaults on invalid" contract |
| Front-end control (relay/attenuator word, DAC) | `frontend.c` | V9 shift chain pins differ; word layout unknown | **not shareable** | keep behind a `fe_pd` pin driver (already abstracted) |
| Key scan | `keypad.c` | pins differ; key codes differ | **not shareable** (state machine pattern is) | |
| USB (MUSB device, CDC) | `usb_*.c` | MOD V9B4 has its own command channel and ring buffers (`GEN3_MAPPING.md`) | **driver shareable; protocol not** | V9 MOD protocol (`#KEY`, `#WAV2`, `#ECHO`) is a different, community-owned protocol; no compatibility claim; native protocol is `V10_NATIVE_PROTOCOL.md` |
| Application state/UI | `app*.c` | layout is V10-native | **not shareable now** | extract only after the measurement/derivation layers are verified on V9 |
| boot0 / DRAM | not in native image | skysurf analyses the V9/V10 boot0 DRAM path (anchors match); `dram_model.c` is an arithmetic model | **out of scope** | stays skysurf's domain; the interface in `f1c100s_startup.h` is the agreed seam |

## 3. Proposed layering (no refactor performed)

```
core_dso/         settings model + derivation, measurement engines, acquisition state machine, calibration contract
  needs: struct fpga_ops (+ optional ready()), struct lcd_backend, struct fe_pd, nvm reader callback
shared_f1c100s/   SoC drivers (already exists)
boards/<pcb>/     pins, LCD backend, panel, FPGA transport, flash geometry, power roles
targets/<app>/    application, UI layout, USB protocol
```
Today `core_dso` content lives in `shared_f1c100s/src` (names such as `meas_stock.c`, `acq_derive.c` carry no V10 pin dependence). A future split is a **file move plus interface headers**, not a rewrite; **it requires prior approval and is not part of this assignment.**

## 4. What can be shared without risk right now
1. Interface contracts as documentation: the `fpga_ops`, `lcd_backend`, `fe_pd`, `nvm reader` signatures and their behavioural rules (bounded waits, validate before write, no stock bypass).
2. Test vectors derived from *public* behaviour: none are shareable if they come from the stock body (private); synthetic arithmetic tests (`test_r14_meas_host.c`, `test_r23_app_host.c` pan checks) contain no stock-derived data and could be reused as specifications.
3. The CAL-01 findings (`FW_DEV_01_CALIBRATION_INVESTIGATION.md`): F1–F3 concern an algorithm whose V9 twin is reportedly byte-identical; skysurf's V9 measurement work should check whether the same 1010/970 divisors exist (**U**).
4. The SINGLE/STOP position-reference hypothesis (`single_investigation/`): the native code follows the V10 selector (latched pair `s[0x80]/s[0xC0]` when `s[0]==0`, live pair otherwise), which matches the V10 facts reported there; the V9 stale-reference hypothesis does not apply to the native V10 code.

## 5. Authorship and licensing boundaries
* This repository is MIT-licensed for its **own original** code (`LICENSE_SCOPE.md`). skysurf R02–R04 and other community packages carry **no licence notice**: used as evidence only; no source copied; no licence is assigned on anyone's behalf (`history/UPSTREAM_SKYSURF_R04.md`).
* XBoot reuse is documented separately (`licenses/XBOOT_REUSE.md`).
* V9 MOD firmware (Tim Schuerewegen lineage, H1BAN maps) is third-party; **any future shared layer must either be independently written here or imported under an explicit licence from its author**. The measurement and derivation layers here were reconstructed from V10 instructions and tested against the stock code locally; they are not copies of V9 sources.
* Credit lines are unchanged (`NOTICE`, `LICENSES_AND_PROVENANCE.md`).

## 6. Recommended next steps (coordination, not code)
1. Offer skysurf the interface contracts (§4.1) and ask whether his V9 measurement/derivation analysis confirms the identical-code claim and the 1010/970/1000 divisors.
2. Agree a licence (or an explicit "evidence only" statement) for any V9 material before any shared code is considered.
3. If both sides want a shared core, do the file split **after** a V9 verification pass of `acq_derive.c` and `meas_stock.c` against V9 stock, with a separate approved assignment.
