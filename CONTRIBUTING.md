# Contributing

Technical collaboration is welcome: reviews, corrections, hardware observations, and answers to the concrete questions in `docs/COLLABORATION_OPPORTUNITIES.md`.

## Ground rules
1. **Tag your evidence** with S/R/H/I/U/HW (`docs/history/EVIDENCE_CLASSES.md`). A claim without a tag is treated as **U**. HW means *you* observed it on a real unit — say which PCB revision and firmware.
2. **Never post** flash dumps, the 11-byte lock block at 0xF000, UID-derived data, calibration/settings sectors, screenshots/records stored on the instrument, or proprietary firmware. Hashes are fine.
3. **Do not claim hardware validation** for results that come from software analysis or host tests.
4. Do not propose changes that disable the watchdog, bypass the FPGA self-test, expose unrestricted memory/flash/FPGA writes, or enable `#KEY` by default.
5. Do not assign licences to other people's work. If you contribute code, state its origin and your licence intent; third-party code with an unclear licence will not be merged.
6. Reproducibility first: include exact commands, tool versions and expected hashes with any build or test report.

## Useful contributions
* Observations on PCB V10.1.1-III from a **non-destructive** session (reads/ID only) or from UART2 captures (see `docs/history/UART_DIAGNOSTICS.md`; receive-only).
* Review of the hook semantics (`gen3_hooks.S`, `docs/history/PLACEMENT_STATUS.md`, `docs/USB_ARCHITECTURE.md`).
* FPGA register meaning, ADC mapping, trigger and timebase evidence, with the instructions/addresses that support it.
* Independent builds with other compilers (report hash differences).

Use the project thread/issue tracker where this package is published. Include the package version (R8.1) and the output of `verification/verify_package.sh`.
