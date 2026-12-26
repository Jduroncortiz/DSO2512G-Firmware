# Start here

**DEVELOPER PREVIEW — NOT PHYSICALLY VALIDATED — NOT READY FOR GENERAL INSTALLATION.**

**Experimental firmware. Not physically validated and not intended for general installation. Hardware evaluation must follow the documented backup, recovery qualification and controlled commissioning procedures.**

1. Read `README.md` (what/why) and `KNOWN_LIMITATIONS.md` (what is *not* known).
2. Install the toolchain and build: `BUILD_INSTRUCTIONS.md` (about 5 minutes; Linux x86-64 was the only environment exercised).
3. Run `bash verification/verify_package.sh <XPACK_DIR>` — checks the checksum manifest, builds both tracks, runs all host tests and (with an optional stock-application input you supply) reproduces the frozen R8.1 application hash.
4. Understand the evidence vocabulary: `docs/history/EVIDENCE_CLASSES.md`. Tags: **S** stock-binary fact, **R** reconstructed, **H** host-tested, **I** inference, **U** unknown, **HW** hardware-validated (nothing is).

## Reading order by interest

| If you care about… | Read |
|---|---|
| The PC interface | `docs/USB_COMMAND_REFERENCE.md`, then `docs/USB_ARCHITECTURE.md` |
| Acquisition / FPGA | `docs/FPGA_PROTOCOL.md`, `docs/ACQUISITION_PIPELINE.md` |
| Flash, boot, recovery | `docs/FLASH_LAYOUT.md`, `docs/HARDWARE_ARCHITECTURE.md`, `docs/HARDWARE_RECOVERY.md` |
| How the extension is patched in | `docs/history/PLACEMENT_STATUS.md`, `docs/FIRMWARE_RECONSTRUCTION.md`, `patcher/` |
| Standalone firmware | `v10_firmware/BUILD.md`, `v10_firmware/docs/`, `docs/FIRMWARE_RECONSTRUCTION.md` |
| Where help is needed | `docs/COLLABORATION_OPPORTUNITIES.md` |

## Directory map (original names kept so existing Makefiles keep working)

| Directory | Indicative role |
|---|---|
| `v10_firmware/` | Track A: standalone firmware sources, boards, linker script, host tests |
| `arm_build/` | Build system, linker scripts and symbol scripts for Track B (and the minimal V10 test target) |
| `reconstructed_firmware/gen3_pcb1011/` | Track B: C/ASM sources of the USB/WAV3 extension and host tests |
| `reconstructed_firmware/maps/` | Function, symbol and register maps (JSON/CSV) |
| `patcher/`, `manifests/r8_1/` | Deterministic patch tooling; frozen R8.1 manifest and payload |
| `tools/` | Offline helpers: stock-image inspection, read comparison, full-flash builder |
| `docs/` | Consolidated technical documentation; `docs/history/` keeps the original per-iteration reports |
| `verification/` | Package verification script and expected hashes |
| `examples/` | Small host-side WAV3 parser example |
| `LICENSE`, `LICENSE_SCOPE.md`, `licenses/` | MIT licence for original contributions, its scope, and the third-party reuse record |
| `v10_firmware/stock_derived/` | How to generate the stock-derived LCD init table locally |
