# Flash layout (W25Q32JV, 4 MiB), V2.0.5-III

Tags: **S** from the stock binaries/boot0, **I** inferred. This is the layout of a *unit's* flash; the content of the unit-specific regions is private and not distributed.

| Offset | Size | Content | Class used by this project's tooling |
|---|---|---|---|
| 0x000000 | 0x3000 | boot0 `eGON.BT0` (BROM checksum at 0x0C) | immutable (SHA-256 pinned) |
| 0x003000 | 0xC000 | 0xFF | stable |
| 0x00F000 | 11 B | per-unit lock block: bytes 0–7 = flash UID XOR "Dso_seed"; [8] boot-source flag (0x5D → 0x170000); [9] 0x28 → FPGA upload path; [10] spare. **Unit-specific; never copy between units, never publish.** | unit-specific |
| 0x010000 | 0x1000 | stage data (1,064 B used) | stable |
| 0x030000 | 32 B | application header: `FF×8`, ".EXE", u32 @+0x0C (ignored by boot0), u32 size @+0x10 (**includes header**), "EXEC", 0×8 | immutable (stock) |
| 0x030020 | size−0x20 | application body → runtime 0x80000000 (stock V2.0.5-III ends at 0xCE400) | immutable (stock) |
| 0x0CE400… | → 0x170000 | erased (0xFF) in the stock layout; the R8.1 extension is appended here | must be erased for the builder |
| 0x170000 | 0x140000 | secondary (udisk-updated) application slot | not used |
| 0x2B0000 | 0x159 | sysParm settings struct + marker 0x63 (save routine 0x8001B724) | mutable |
| 0x2B1000 | 0x8E | calibration record (reader 0x8001AEE8) | unit-specific |
| 0x2F2000 | 0x208 | record (0x8001BA7C) | mutable |
| 0x2F3000+n·0x800 | 2 KiB pages | tables, to 0x2FC7FF | mutable |

Update files (vendor): 0x20-byte header `060000EA,0,0,00 02 00 <hwid>,size(=file length),0…`; hwid byte @0x0F: 3 Gen-III, 2 V1.3.0C/1.2.9C, 1 V1.2.8B; the stock updater requires 3 and a body identical to the flash body from 0x30020.

Application image sizes: stock 0x9E400 B (648,192); R8.1 modified 658,592 B (range [0x30000, 0xD0CA0)). Primary slot capacity ≤ 0x140000.

Which regions change during normal operation (I, to be confirmed on a unit): settings, record, tables, possibly calibration — hence a pre-programming re-read is required whenever the instrument has been powered since the last verified backup (`docs/HARDWARE_RECOVERY.md`). Machine-readable baseline: `patcher/supported_flash_baseline.json`.

Earlier text on `0x180000+` as "FPGA staging" is unsupported (`docs/history/SECONDARY_SLOT_ANALYSIS.md`).
