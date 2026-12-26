# DSO2512G V10 — Developer Preview (R8.1)

[![Firmware & Host Verification](https://github.com/Jduroncortiz/DSO2512G-Firmware/actions/workflows/ci.yml/badge.svg)](https://github.com/Jduroncortiz/DSO2512G-Firmware/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT%20(Original%20Work)-blue.svg)](LICENSE)
[![SoC: Allwinner F1C100s](https://img.shields.io/badge/SoC-Allwinner%20F1C100s%20(ARM926EJ--S)-00599C.svg)](docs/HARDWARE_ARCHITECTURE.md)
[![Target: PCB V10.1.1-III](https://img.shields.io/badge/Target-DSO2512G%20V10.1.1--III-f59e0b.svg)](COMPATIBILITY.md)

> **DEVELOPER PREVIEW — NOT PHYSICALLY VALIDATED — NOT READY FOR GENERAL INSTALLATION.**
>
> Nothing in this package has been programmed into, booted on, or run on a physical oscilloscope. Everything described as "working" below means *compiles, links, and passes host-side software tests* (evidence tag **H**). No result carries the hardware-validated tag **HW**. Do not install anything derived from this package on an instrument you cannot recover by external SPI-flash programming. No ready-to-flash image is distributed.

> **Experimental firmware. Not physically validated and not intended for general installation. Hardware evaluation must follow the documented backup, recovery qualification and controlled commissioning procedures.**
>
> **Branches.** `main` = reviewed, frozen R8.1 Developer Preview (checksum-verified by `verification/verify_package.sh`). `develop` = cumulative, **unvalidated** native V10 development (R9–R25-R1, local candidates only, never installed). Historical `v10-rN` branches are preserved checkpoints. See `docs/WORKSPACE_LAYOUT.md` and `verification/README.md`.

## What this is

Source code, patch tooling and reverse-engineering notes for the **ZEEWEII DSO2512G** oscilloscope, hardware revision **PCB V10.1.1-III** (Allwinner F1C100s, ARM926EJ-S; Winbond W25Q32JV 4 MiB SPI flash; stock firmware **V2.0.5-III**). It contains two clearly separate development tracks:

| | Track A — standalone V10 firmware | Track B — modified stock firmware (R8.1) |
|---|---|---|
| Idea | A from-scratch application for the F1C100s on this PCB, **designed for loading by the stock boot0** (the standalone target has never been physically demonstrated to boot) | A small extension appended to the *stock* V2.0.5-III application, adding a USB CDC command channel and waveform export |
| Directory | `v10_firmware/`, `arm_build/minimal_v10/` | `reconstructed_firmware/gen3_pcb1011/`, `arm_build/`, `patcher/`, `manifests/r8_1/`, `tools/` |
| State | Bring-up target and drivers compile; host-tested; **not a replacement for the stock firmware** and not an oscilloscope application | Extension compiles and links; patch applies byte-exactly to the matching stock body; host-tested; frozen as R8.1 |
| Stock input needed | Yes, for the LCD init table: it is stock-derived and **not distributed**; generate it locally from your own compatible stock body (`v10_firmware/stock_derived/README.md`) | **Compiling the extension: no.** Regenerating the patch payload and manifest: your compatible stock body. Producing a modified application image: your own stock application image. (Nothing stock is distributed.) |

Track A is *not* a complete replacement for the stock firmware: it initialises the display, backlight, timers, UART, SPI1/FPGA link and front-panel inputs and shows a status page. It has no oscilloscope UI, no acquisition application, no calibration and no power management.

## What has been achieved (all software-level)

* Boot flow of the F1C100s boot0, the flash layout, the per-unit lock block mechanism, and the application header/scatter-load layout of V2.0.5-III were analysed (**S**).
* An extension region (0x81209000–0x81211000) with a USB CDC-ACM command channel on the *stock* USB stack, installed through 16 hash-checked patch edits and a relocated scatter table (**S/R/H**).
* Fixes for stock USB defects: full-speed descriptor mismatch, stale max-packet state after bus-reset speed renegotiation (**S/R/H**).
* `#WAV3,1`: a versioned, raw waveform snapshot export with an observed-refresh counter (`REF`), a response counter (`EXP`) and an explicit unavailable capture-sequence field (`CAP=NA`) (**R/H**).
* Opt-in non-modal CDC (`#MODE,LIVE`) that returns from the stock modal "USB connect" screen so the main acquisition loop keeps running (**R/H**).
* Deterministic patcher and verifier; a backup-based full-flash image builder with read-comparison gating (offline tools, **H**).
* Standalone V10 drivers re-derived from stock instruction sequences: PIO, timer, PWM backlight, UART2, SPI1 FPGA frames, burst sample reads, acquisition ring arithmetic, LCD initialisation (81 events), graphics primitives (**R/H**).

## What can be compiled today

```
make -C arm_build             # Track B extension (default target g3) -> arm_build/out/g3_ext_full.bin (7168 B); no stock input
make -C arm_build minimal     # minimal V10 probe (compile/link only)
make -C v10_firmware STOCK_BODY=/path/stock_body.bin   # Track A bring-up; generates the stock-derived LCD table locally
make -C arm_build hosttest-g3 # Track B host tests
make -C v10_firmware hosttest hosttest-r5   # Track A host tests
```
Reference toolchain: xPack GNU Arm Embedded GCC **14.2.1-1.1**. Details: `BUILD_INSTRUCTIONS.md`.

## What remains incomplete

Physical validation of *everything*; acquisition semantics (channel mapping, trigger position, sample timing, calibration to volts, capture freshness); FPGA register map beyond a handful of registers; power management and the power-off path; the standalone application beyond bring-up; a reliable, demonstrated in-circuit programming/restoration procedure. See `KNOWN_LIMITATIONS.md` and `docs/COLLABORATION_OPPORTUNITIES.md`.

## Licence
Original project contributions are licensed under the **MIT licence** (`LICENSE`; scope in `LICENSE_SCOPE.md`). The licence never covers stock firmware, stock-derived data (the LCD init table is not distributed; you generate it locally) or third-party material, whose own terms apply.

## Where to start

* `START_HERE.md` — five-minute orientation and reading order.
* `BUILD_INSTRUCTIONS.md` — exact build, test and reproduction commands.
* `docs/USB_COMMAND_REFERENCE.md` — the implemented PC command interface.
* `PROJECT_STATUS.md` — component-by-component evidence table.
* `LICENSES_AND_PROVENANCE.md` — attribution, licensing status and exclusions.
* `docs/COLLABORATION_OPPORTUNITIES.md` — concrete open technical questions.

## Installation warning
Experimental installation should only be considered by developers who have **demonstrated recovery capability** (a verified full-flash backup *and* a demonstrated, tested way to restore the flash on a spare chip). Reading a flash is not the same as restoring one. This package contains no flashable images and no programming procedure.

## Why a Developer Preview and not a release

The patch has never been run on hardware, the recovery procedure has not been demonstrated end-to-end (reading a flash chip is not the same as restoring one), and several behaviours (UI repaint after leaving the USB screen, CDC link survival, settings persistence) can only be judged on a real instrument. The package exists so other developers can review, reproduce and challenge the engineering.

## Contributing

See `CONTRIBUTING.md`. Please do **not** post flash dumps, lock-block bytes, calibration data or full firmware images.

## Credits

H1BAN (decompiled firmware and function map), skysurf (offline analysis; SINGLE-acquisition hypothesis), Tim Schuerewegen and the earlier MOD authors, fpv191. Details and licensing status in `LICENSES_AND_PROVENANCE.md`.
