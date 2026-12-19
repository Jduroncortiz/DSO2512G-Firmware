# Minimal V10 firmware - evidence and reuse notes (not bootable-validated; nothing here was run on hardware)

## Public framework review (metadata only, via GitHub API; code not copied)
| repo | licence | use |
|---|---|---|
| nminaylov/F1C100s_projects | GPL-3.0 | reference only (UART/GPIO register usage, dram .ld). Copying code would make a combined work GPL-3.0; compatibility with the community package must be decided by the maintainers first. |
| minilogic/f1c_nonos | none declared (all rights reserved by default) | reference only; no code reuse without author permission. |
| xboot/xboot (mach-f1c100s) | MIT | reusable with attribution: register headers (reg-ccu/reg-dram/reg-tcon/reg-debe), sys-dram.c, start.S, sys-uart.c. Candidate source for DRAM init - but the stock boot0 already initialises DRAM (fn 0xD7C, 32 MB), so V10 loaded by stock boot0 does not need a DRAM init at all. |

## Verified from stock boot0 (static disassembly, R1 0x1454-0x1A24)
- LCD is NOT driven by the F1C100s TCON in boot0: it uses a GPIO-bit-banged parallel bus on port D (data reg 0x01C2087C = PD_DAT).
  - cmd write fn 0x1454: PD[7:0]=cmd, then PD8 set / PD9,PD10 set sequence; data write fn 0x1480: PD[7:0]=data, bits 0x200/0x100/0x400 strobed.
  - Commands 0x2A / 0x2B / 0x2C = standard MIPI DCS CASET / PASET / RAMWR (window fn 0x1888, pixel fill 0x19C8/0x1924).
  - Same PD_DAT literal is used by app code at 0x8000979C, 0x800126B0, 0x80012938, 0x80015220-0x800152E0 (display + key matrix share port D?) - U.
- Therefore a minimal LCD path = replay of the stock window/fill routines; the controller init table itself is still to be located (U). Not invented.

## Plan / status
1 startup+memory: stock boot0 already provides DRAM + loads image at 0x80000000 -> reuse arm_build/minimal_v10/start.S (mode stacks as stock). DONE (builds, not run).
2 UART: needs UART0 pin/clock evidence from boot0 (not yet extracted) - NEXT.
3 LCD: reuse stock bit-bang routines (addresses above) once the init table is located.
4 buttons: key scan fns 0x80012764/0x8001A1E4 (app) - same PD port; to be derived.
5 power latch / shutdown: not yet located.
FEL RAM execution: F1C100s BROM FEL (USB, VID:PID 1F3A:EFE8) can load to SRAM/DRAM and run; DRAM must be initialised first by a small SPL (boot0 does it only on the flash path). First physical acceptance would be a FEL-loaded UART banner - Operator-controlled, not authorised here.
