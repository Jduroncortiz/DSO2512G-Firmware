# Hardware recovery (read this before touching a unit)

**NOTHING IN THIS PACKAGE AUTHORIZES PROGRAMMING OR ERASING ANY UNIT.** The package contains no flash image. The recovery material records what was learned; most of it is **not demonstrated**. The detailed operator procedures are in `docs/recovery/` (copied verbatim from the project's evaluation set; the programmer-capability note is provisional).

## SPI flash identification (operator-reported, not independently verified)
JEDEC 9F = EF4016, 90 = EF15, AB = 15, 15 = 6060 (Winbond W25Q32JV). Chip: SOIC-8.

## Established read-only arrangement (operator-reported)
* CH341B programmer, 25-SPI header → flash: pin 1→1 (CS), 2→2 (MISO), 4→4 (GND), 5→5 (MOSI), 6→6 (CLK); programmer pins 3, 7, 8 open. SOIC-8 clip; software AsProgrammer v2.1.2.
* **Flash VCC comes from the instrument's own supply, not from the programmer**: holding the instrument's POWER button maintains the native flash supply (measured 3.300 V).
* F1C100s RESET terminal A (previously traced to pin 70) tied through 1 kΩ to GND, holding the processor in reset so it does not contend on the SPI bus.
* **Never touch or re-seat the clip while the board or programmer is energized.** Contact changes only with POWER released, the reset hold removed and the CH341B unplugged.

## Distinct claims (never conflate)
| # | Claim | Status |
|---|---|---|
| 1 | Flash identification | achieved historically (operator evidence) |
| 2 | Verified backup (≥ 2 independent full reads with identical SHA-256, stored with the files) | **not established** |
| 3 | Spare-chip programming (program + read back a spare W25Q32JV with the same tool chain) | not done |
| 4 | In-circuit programming of the unit | not done |
| 5 | Demonstrated restoration (original image rewritten, whole-chip read-back equal to backup ×3, unit boots stock) | **not done** |
Only (5) shows a candidate can be undone. External SPI programming is the only recovery path considered usable; the secondary slot, selector-clear and FEL shortcuts must not be relied on.

## Offline helpers (files only; no hardware access)
* `tools/compare_flash_reads.py` — compares ≥ 2 distinct full reads, checks boot0 BROM checksum/pinned hash, application header and pinned body, erased area, lock-block rule; writes a `ready` report. Refuses identical paths/symlinks and overwriting reports.
* `tools/build_flash_image.py` — builds a candidate full image **from the user's own verified backup**; re-derives the application from the backup and requires byte equality; reports exact changed byte ranges, 4 KiB sectors and 256 B pages; forces non-programmable status suffixes in file names; `physical_programming_authorized` is always false. Needs inputs this package does not contain.
* `tools/flash_baseline.py` — shared validators (pinned boot0/body, layout classes, lock rule; baseline data in `patcher/supported_flash_baseline.json`).

## Programmer capability (provisional; documentation-based)
Whether CH341B/AsProgrammer can do selective sector programming has **not been established**: the maintained-fork documentation reviewed describes a whole-chip erase and does not document addressed sector erase or addressed writes, but absence of documentation is not proof of absence. Until established, only non-destructive reads and blank-spare-chip programming are assumed. flashrom's `ch341a_spi` with layout files can erase/write selected regions but requires a driver change (WinUSB/libusb) on Windows. **Not tested with the actual programmer, driver or software.** See `recovery/PROGRAMMER_CAPABILITY_R8_1.md`.

## Known limitations of in-circuit access (U)
Required POWER-hold duration for a full read and for long writes; whether the 1 kΩ reset hold remains valid across a 4 MiB read or a long erase/program cycle; whether regions assumed stable truly are on a real unit; back-powering/contention behaviour.

## Pre-programming rule (if you ever program)
Do not power up any intermediate state; keep RESET asserted from the first erase until the complete candidate is programmed and the whole chip verified; any difference between fresh reads and the verified backup means STOP and rebuild from a new backup; restore from backup before any power-up if a step fails. These are design rules recorded for reviewers, not instructions.

## What a stock-firmware reader needs
Two or more identical full reads, SHA-256 recorded, kept private. The application region can then be extracted per `COMPATIBILITY.md`.
