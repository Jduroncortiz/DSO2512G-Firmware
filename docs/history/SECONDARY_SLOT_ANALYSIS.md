# Secondary application slot (flash 0x170000) — feasibility analysis (offline, evidence-based)

Status: analysis only. **No hardware writes and no selector changes were made or are proposed for execution here.**
Evidence tags: V = verified in disassembly of boot0 / V2.0.5-III body; O = observed in Operator-supplied dumps (aggregate occupancy only); U = unverified.

## What is established
| Item | Evidence |
|---|---|
| boot0 reads 9 bytes at 0xF000, checks bytes 0-7 against flash-UID XOR "Dso_seed" (mismatch -> halt) | V (boot0 0x2A4-0x2F0) |
| boot0 calls input-sampling fn 0x270C; if it returns 0x46 it rewrites lock[8]=0 (flash write at 0xF000), i.e. a power-on input combination clears the selector | V for the flow (0x2F4-0x310); which inputs yield 0x46: U (not decoded) |
| lock[8]==0x5D -> header (0x20 B) is read from 0x170000, body from 0x170020, length = hdr size - 0x20, copied to 0x80000000 and executed; otherwise the same from 0x30000 | V (boot0 0x314-0x370) |
| Slot images use the same header format; boot0 performs no checksum/signature check | V (same code path as primary) |
| The stock app's udisk updater (0x8000E8xx-0x8000ECxx) writes the received file contiguously from 0x170000 in 4 KiB steps (`flash_write(0x170000 + n*0x1000, buf, 0x1000)` via 0x20BBC, ceil(len/4096) steps), then writes lock[8]=0x5D, lock[9]=0 or 0x28, lock[10] | V |
| FPGA upload path flag: lock[9]==0x28 | V (written there; consumer analysis in earlier docs) |
| Observed dumps (8 files supplied, 4 MiB each): in the three full dumps blocks 0x17 and 0x18 (0x170000-0x18FFFF) are entirely 0xFF and lock[8]=0; occupied regions: 0x000000-0x02FFFF, 0x030000-0x0CFFFF (app), 0x2B0000, 0x2F0000 | O |

## Correction to earlier documentation
`FLASH_LAYOUT.md` listed "0x180000+ FPGA firmware staging used by updater". **That is not supported by evidence.** The only `0x180000` construct in the app (0x8000FBC4) is part of a status-word computation, not a flash address; the dumps show 0x180000 erased. Treat 0x180000+ as *unknown/unused so far* (U), not as staging. FPGA bitstream storage/loading remains documented under the existing FPGA analysis.

## Slot boundaries
* Lower bound 0x170000 (V, fixed in boot0 and in the updater).
* Upper bound: the updater writes `ceil(len/4096)` blocks with **no bound check found in the traced region** (U: remaining checks inside the file-validation code not traced). A stock-size image (0x9E3E0 body + 0x20 header = 0x9E400 B) ends at 0x20E400.
* Next known non-empty region above: sysParm at 0x2B0000 (V). Hence at most **0x140000 B (0x170000-0x2AFFFF)** are available without touching known data — identical to the primary slot size (0x140000). Content of 0x20E400-0x2AFFFF in a unit that has *used* the updater is U (the supplied dumps predate any update).
* The primary slot 0x30000-0x16FFFF (0x140000 B) is bounded by the secondary slot start. A V10 image is far smaller, so size is not a constraint.

## Can it host an experimental V10 firmware while preserving the original app?
Technically yes, by construction of boot0: an image with the standard 0x20 header at 0x170000 plus lock[8]=0x5D boots instead of the primary. The original primary app remains untouched.

Requirements/risks (all U unless stated):
1. The selector lives in the per-unit lock block (flash 0xF000, 11 B), which is also UID-bound. Setting it means a 4 KiB sector erase/program of the sector containing the lock block and the boot0 sector neighbourhood (0xF000 lies inside boot0's first 64 KiB block; sector erase size 4 KiB assumed from the updater's 4 KiB stepping). A failure in that rewrite can corrupt the UID check and halt boot0 (it halts on mismatch — V). **This is the single dangerous step; no recovery by software exists once boot0 halts except external SPI programming.**
2. Recovery: boot0 contains an input-dependent selector-clear path (0x46), so a held input combination at power-on may revert to the primary — which inputs: **not yet decoded**; do not rely on it until decoded and validated by the Operator. The F1C100s BROM FEL mode (USB) is the independent last resort (boot-medium dependent, U for this PCB's FEL trigger).
3. Stock updater side effect: using the stock "udisk update" with a V10 file is not applicable (it requires hwid 3 and a body identical to the flash body from 0x30020 — earlier analysis); V10 images must therefore be placed by an external programmer or by a custom updater (out of scope here).
4. Because the stock app can rewrite lock[8]=0x5D after any official update, an official update would silently reselect 0x170000 and overwrite the experiment; conversely an experiment placed there is lost on the next update.
5. Interaction with the Gen-III USB extension: none (that extension lives in the primary-slot body).

## Recommendation (no action taken)
* Experimental V10 firmware should target the secondary slot **only as a build/layout convention for now** (link at 0x80000000 with the 0x20 header, ≤0x140000 B), and be exercised first via FEL/RAM execution where available.
* Do not change the selector until: (a) the 0x270C input combination that clears it is decoded and the Operator has confirmed they can use it; (b) an external SPI programmer is on hand; (c) the lock-block sector write is verified byte-exact in a dry run against a *copy* of a dump (host-side only).
* Decode next (offline, no hardware): inputs sampled by 0x270C; bound checks in the updater's file validation; consumers of lock[9]==0x28.

## Addendum — upstream evidence (skysurf R03)
skysurf's R03 report states that in two *modified* dumps an exact V9B6 PCB914 image (length 0x90E00) sits at 0x170000 (Gen-2 hardware, different boot0 lineage). This independently shows the 0x170000 slot being populated and used by a third party on a related unit; it does not validate the procedure on Gen-III/V10 and the selector semantics above remain per our boot0 reading.

## R4 independent static follow-up
The selector-clear return code is generated by the last column scan of the V10 boot0 input routine at 0x270C. At 0x28B8 the routine clears PD_DAT bit 12 from its column selection word, then reads PD_DAT at 0x28D8. The branch at 0x28DC–0x28FC returns 0x46 if bits 20 and 17 are both set and bit 0 is clear; the earlier column branches must not have returned a different code. The register literal at 0x2968 is 0x01C2087C. This is a static electrical condition, NOT a known physical key combination; do not drive pins, change the selector, or attempt this sequence based on it. Board mapping, timing, actual flash-write behavior and recovery reliability remain unvalidated.

## R5 follow-up — boot0 selector-clear condition vs the V10 key matrix
boot0 0x270C-0x2944 (verified in disassembly of the R1 SPL, byte-identical to the Operator's donor per Operator report): the routine sets PD bits 9-12 (mask 0x1E00) and clears one of them per pass (0x200, 0x400, 0x800, 0x1000), reading PD_DAT bits 20, 17 and 0 after each pass. The final pass (PD12 low) returns **0x46** (selector clear, `lock[8]=0`) only if PD20=1, PD17=1 and PD0=0 (0x28DC-0x28FC); other combinations return 0x3C-0x48 / 7-12 codes that boot0 does not use for the selector.
Cross-check against the V10 application: the app uses **PD0-PD10 as the LCD data/control bus (PD9=RS, PD10=CS)**, PD17-PD19 as the front-panel shift-chain outputs and PD11/PD12 as the matrix row inputs. boot0's scan therefore drives lines that are LCD signals in the app and samples PD17, which is a *driven output* in the app. The boot0 routine does not correspond to the app's key matrix; it appears to be inherited from another board layout (compare skysurf R07: V9 uses PD9/PD10/PD11 for the shift chain and PD0/PD12 as inputs).
Consequences: (1) no physical button combination can be derived for V10 from this code; (2) the electrical condition may be unreachable or undefined without external forcing of PD17/PD20/PD0; (3) the selector-clear must NOT be relied on as a recovery mechanism. Missing/corrupted secondary application: boot0 performs no validation (size read from the slot header, copied and jumped to) — a bad slot header leads to a crash or hang, not a fallback (V: no checksum/branch back to 0x30000 exists after the 0x5D decision).
Recommended recovery basis: external SPI programmer (ROM FEL as the secondary option, FEL trigger on this PCB unverified). No hardware action performed.
