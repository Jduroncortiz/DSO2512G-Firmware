# Gen-III flash layout (W25Q32JV, 4 MiB) — V unless marked
| Offset | Size | Content |
|---|---|---|
| 0x000000 | 0x3000 | boot0 `eGON.BT0` (BROM checksum stored @0x0C; algorithm: sum32 of LE words, word 3 replaced by 0x5F0A6C39) |
| 0x003000 | 0xC000 | 0xFF |
| 0x00F000 | 11 B | per-unit lock block: bytes 0-7 = flash UID XOR "Dso_seed", [8] = boot-source flag (0x5D → boot 0x170000), [9] = 0x28 → FPGA upload path in app, [10]. **Unit-specific: never copy between units/publish.** |
| 0x010000 | 0x1000 | stage data (1064 B used) |
| 0x030000 | 32 B | app header: FF*8, ".EXE", u32 @+0x0C (ignored by boot0), u32 size @+0x10 (**includes header**), "EXEC", 0*8 |
| 0x030020 | size-0x20 | app body → runtime 0x80000000 (2.0.5: ends 0xCE400) |
| 0x170000 | | udisk-updated app slot (selected when lock[8]==0x5D) |
| 0x180000+ | | unknown/unused (earlier "FPGA staging" claim unsupported; see SECONDARY_SLOT_ANALYSIS.md) |
| 0x2B0000 | 0x159 | sysParm struct (0x158 B from RAM 0x801B1FB8) + marker 0x63; save fn 0x8001B724 |
| 0x2B1000 | 0x8E | calibration record (reader spi_8001aee8) |
| 0x2F2000 | 0x208 | record |
| 0x2F3000+n*0x800 | 2 KiB pages | tables, to 0x2FC7FF |
Update files: 0x20-byte header `060000EA,0,0,00 02 00 <hwid>,size(=file length),0…`; hwid byte @0x0F: 3 Gen-III, 2 V1.3.0C/1.2.9C, 1 V1.2.8B; app updater requires 3, body identical to flash body from 0x30020.
Addresses are for 2.0.5-III; other fields (0x2B0000…) are shared with 2.0.1/2.0.3 by struct-size parity (I).
