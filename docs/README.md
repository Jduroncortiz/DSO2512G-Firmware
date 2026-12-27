# Documentation index

Consolidated documents (this directory): `HARDWARE_ARCHITECTURE`, `FLASH_LAYOUT`, `FPGA_PROTOCOL`, `ACQUISITION_PIPELINE`, `USB_ARCHITECTURE`, `USB_COMMAND_REFERENCE`, `FIRMWARE_RECONSTRUCTION`, `HARDWARE_RECOVERY`, `COLLABORATION_OPPORTUNITIES`.

`history/` — the original per-iteration reports, kept verbatim for traceability (they use internal iteration labels R4–R8.1 and some paths such as `recovery/…`, `community_release/…` or `analysis/…` that referred to the development tree; the corresponding files are in this package under `docs/`, `docs/recovery/` or `docs/history/`). Where a consolidated document and a history report disagree, the consolidated document and `KNOWN_LIMITATIONS.md` take precedence. Some history documents name archives and files from the development environment that are **not** part of this package.

`recovery/` — operator procedures prepared for non-destructive hardware sessions (not authorization to program).
`maps/` — CSV additions to the function map (JSON maps are in `reconstructed_firmware/maps/`). `single_investigation/` — SINGLE-acquisition study (static analysis).

## FW-DEV-01 (native firmware completeness)
- `FW_DEV_01_COVERAGE_MATRIX.md` — stock vs native function coverage (offline status only)
- `FW_DEV_01_CALIBRATION_INVESTIGATION.md` — CAL-01 static investigation
- `FW_EMULATOR_HARDWARE_INTERFACE.md` — hardware interface reference for the separate emulator project
- `FW_DEV_01_V9_V10_ARCHITECTURE.md` — V9/V10 comparative architecture
- `FW_DEV_01_ROADMAP.md`, `FW_DEV_01_HANDOFF.md` — roadmap and technical handoff
- `FW_DEV_02_HANDOFF.md` — FW-DEV-02 handoff (stopped navigation, cursors, native measurements); `FW_DEV_02_CAL01_QUANTIFICATION.md`; `FW_DEV_02_EMU02_RESPONSE.md` (layout fixes, acquisition readiness predicate)
- `FW_DEV_03_HANDOFF.md` — FW-DEV-03 handoff (stack margin and memory layout, retained captures, math channels, FFT, resource assessment, FW-DEV-04 proposal); `FW_DEV_03_DSP_AND_TIMING.md` (capture-ownership table, timing and alignment contract, math/FFT definitions, numerical reference results, ARM cost).
