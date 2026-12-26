# Compatibility and supported baseline

Only **one** configuration is targeted. Anything else is unsupported, and the patch tooling refuses to run on it.

| Item | Value |
|---|---|
| Device | ZEEWEII DSO2512G |
| PCB | V10.1.1-III |
| Stock firmware | V2.0.5-III (hardware id byte 3, "Generation III") |
| Processor | Allwinner F1C100s (ARM926EJ-S, ARMv5TE, 32 MB SDRAM at 0x80000000) |
| SPI flash | Winbond W25Q32JV, 4 MiB (JEDEC 9F = EF4016) |
| Pinned application body | 648,160 bytes (0x9E3E0), SHA-256 `34ea72acf71454fb8a9170666cfd148e84dbccf53305fc79a118c25b59f6be9a` |
| Application header (32 B at flash 0x30000) | `ffffffffffffffff 2e455845 03000000 00e40900 45584543 0000000000000000` (size field 0x9E400 = header + body) |
| boot0 (flash 0x0–0x2FFF) SHA-256 (builder's baseline check) | `4c1c1a1a99a1d2c59853365d9af5e616e0dd459b71210714094916c4d5fc85c4` |
| **Frozen R8.1 application image** (header + patched body, 658,592 B) SHA-256 | `033aa815bafd6924f9a089df3c14e5eedb47b7460b867003c104add901219c9c` |
| R8.1 extension payload (`manifests/r8_1/gen3_append.bin`, 7,296 B) SHA-256 | `ef810aaa0df8051290b44a92277433dd910f68de2d1306970ce63b30a939d21a` |
| R8.1 patch manifest SHA-256 | `79ed0d8e3f02042c9dfc334202cb1d1c3074d27746b2e3c18edb71cd3123e134` |

## Not supported / known different

* Older PCB generations (V9.x) and stock V1.3.0C / V2.0.1 / V2.0.3 / MOD V8/V9 firmware are *not* targets of the extension; some documents under `docs/history/` analyse them for cross-reference only. Offsets and layouts differ.
* Other V2.0.5-III builds, other W25Q32 vendors/parts, other SPI flash sizes: refused by the tools (hash-pinned) or untested.
* Operating systems: tooling is Python 3 standard library and GNU make; only Linux x86-64 was exercised (see build report). Windows use is expected to work but is **untested**.

## Obtaining the compatible stock input (not distributed here)

The package does not contain any stock firmware. To reproduce the modified application you need the V2.0.5-III application from a legitimate source:

1. **Your own instrument (recommended).** Read the SPI flash externally with a programmer you trust (see `docs/HARDWARE_RECOVERY.md` and `docs/recovery/OPERATOR_SESSION1_NONDESTRUCTIVE.md`; take at least two identical reads). The application is flash bytes `0x30000 .. 0x30000+0x9E400`.
2. **A vendor update file** for V2.0.5-III Gen-III that you are entitled to use (strip the 0x20-byte update header as described in `docs/history/FLASH_LAYOUT.md`; the tools take the body).

Extract and check (Linux example):
```
dd if=flash_read.bin of=stock_app_image.bin bs=1 skip=$((0x30000)) count=$((0x9E400))
dd if=stock_app_image.bin of=stock_body.bin bs=1 skip=32
sha256sum stock_body.bin     # must equal 34ea72ac…6be9a
```
Never publish or attach your flash read or the resulting images: they contain proprietary code and per-unit data.

## Unit-specific data (never shared)

The flash holds a 11-byte lock block at 0xF000 bound to the flash chip's unique ID, calibration at 0x2B1000, settings at 0x2B0000 and records/tables at 0x2F2000+. Treat any full flash read as private. The tools in this package only read files you give them.

## Other PCB revisions
Other revisions (for example V10.1-III) are **not** assumed to be equivalent to V10.1.1-III. A community compatibility report is registered as COMPAT-01 in `docs/COMMUNITY_RESEARCH_BACKLOG.md` and `docs/HARDWARE_QUALIFICATION_MATRIX.md`; it is not validated.
