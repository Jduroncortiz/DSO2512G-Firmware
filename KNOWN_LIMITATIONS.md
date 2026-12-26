# Known limitations

> **Experimental firmware. Not physically validated and not intended for general installation. Hardware evaluation must follow the documented backup, recovery qualification and controlled commissioning procedures.**

**NOT PHYSICALLY VALIDATED.** Limitations are grouped; each states evidence (S/R/H/I/U).

## Validation
* No hardware test of any kind (**U**). All "pass" results are host tests (**H**).
* A recovery path has not been *demonstrated*: flash identification and repeatable reads were reported historically by the operator (not independently verified), but no programming, read-back after programming, or restoration has been done. Reading ≠ programming ≠ restoring.

## Stock-firmware behaviour retained
* Entering the stock USB screen runs a FAT bring-up (`0x80001168`) that **formats the internal FAT disk if mounting fails** (**S**). Unchanged by this project.
* In the stock USB screen acquisition is stopped (modal loop, **S**). Only `#MODE,LIVE` leaves it; the stock screen otherwise exits via watchdog reset.
* In LIVE mode `#MODE,MSC` is refused (a host would see the disk change under it, **I**).
* The extension never starts USB at boot; CDC starts only when the stock USB screen is opened by the user.

## Acquisition and data
* `#WAV3,1` is a **raw buffer export**: unsigned 8-bit samples, offset 128 as stock statistics code reads them (**S**); *not* calibrated voltages.
* Physical channel behind buffer 0/1, trigger position, sample rate/timebase, sample interleaving: **U**.
* **No capture-freshness guarantee**: `REF` counts buffer refreshes the extension *observed*, `CAP` is always `NA` (no completion flag found in the stock worker). `LIVE=1` means "stock worker is being called by the main loop", not "data is new".
* The 300-point path (mode byte 1) does not fill the exported buffers; export is refused (`MODE1`).
* `#WAV2` modes 2/3 (raw blobs of other MOD firmware) do not exist in V2.0.5-III: `#ERR,UNSUPPORTED`. `#WAV2,1` header is mostly zeros (only run-state and CH-B enable filled).

## USB
* Full-speed descriptor correction is runtime RAM patching of five bulk descriptors; HID interrupt endpoints (0x200 at FS) remain out of spec but unused (**S**).
* Behaviour of real hosts (Windows/Linux/macOS CDC drivers) is untested (**U**).
* Remote keys `#KEY` are default-denied; the key-to-function map is not established.
* Unrestricted memory/flash/FPGA read/write commands from the legacy MOD protocol are intentionally not implemented.

## Standalone firmware
* Bring-up only; see `PROJECT_STATUS.md`. Power-latch (PE6) role, PE11 role, shift-chain upper bits, UART2 TX pin, GC9306 parameter count: **U**.
* `minimal_v10/README.md` describes an earlier plan; the `v10_firmware` tree supersedes it.

## Flash and programming
* `compare_flash_reads.py` / `build_flash_image.py` only operate on files. Their compatibility with any particular programmer is provisional. Whether CH341B/AsProgrammer can perform selective sector programming has **not been established** (the documentation reviewed shows only a whole-chip erase; no claim is made either way); flashrom with the CH341 may need a driver change. **Nothing here authorizes or recommends programming a unit.**
* Whether the "stable" flash regions are truly immutable on a real unit, whether the POWER-button hold lasts a long write, and whether the reset hold survives a long erase/program cycle: **U**.

## Build
* Reference compiler only (xPack GCC 14.2.1-1.1). Clang/LLD paths exist in the build files but were not re-verified for this package.
* `make hosttest-g3` emits three `-Wmisleading-indentation` warnings and one unused-variable warning from the (unmodified) test file; they do not affect results.
* `make -C v10_firmware hosttest` needs `mkdir -p v10_firmware/out` on a fresh tree (the `lcd_bringup` build creates it).

## Clarifications (final Developer Preview)
* The compiled R8.1 extension does not require stock firmware. Regenerating the patch payload and manifest requires the compatible stock body; producing a modified application requires your own stock application image. The Track A LCD init table is stock-derived and must be generated locally from that body.
* The standalone target (Track A) is designed for loading by boot0 but has **not been physically demonstrated to boot**.
* `CAP` in `#WAV3,1` is an unavailable capture-sequence field (always `NA`), not an implemented counter.
* CH341B/AsProgrammer selective sector programming has **not been established**; no claim is made that it is unsupported.
* The snapshot implementation prevents software-side overwrite of a response while it is transmitted; hardware-level acquisition coherence is unverified.
* The stock MSC fallback and concurrent acquisition with CDC are implemented but not physically demonstrated.
* Experimental installation should only be considered by developers with demonstrated recovery capability.
