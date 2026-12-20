# J00 baseline (V10 side) — 2026-12-20

Private. Prepared for reciprocal review with skysurf; nothing here relicenses or transfers any source. Evidence tags: S stock binary, R reconstructed, H host-tested, I inference, U unknown. Nothing is hardware-validated.

## 1. V10 baseline actually used
| Item | Value |
|---|---|
| Repository | `Jduroncortiz/DSO2512G-Firmware` (private), local branch `v10-r9` created from `main` |
| `main` commit | `6461034d9afceafb8fc42f59b1dc17935229bb5f`, annotated tag `v10-developer-preview-r8.1` (object `b336df71c25dfcc9f4d0519e01a879baad9106ba`) — unchanged |
| Frozen R8.1 candidate | app image 658,592 B `033aa815…9c9c`, payload `gen3_append.bin` 7,296 B `ef810aaa…d21a`, manifest `79ed0d8e…e134`; public archive `DSO2512G_V10_Developer_Preview_R8_1.zip` 277,652 B `91396669…2f2`. Recomputed hashes of the frozen private files matched `FROZEN_HASHES_AFTER_REV2.txt` after the R9 work. |
| Stock baseline | V10.1.1-III / V2.0.5-III application body 648,160 B `34ea72ac…be9a` (flash 0x30000 + 0x9E400 = 648,192 B incl. 32-byte header); SPL/header/body identical to the fpv191 4 MiB donor (`BASELINE_VERIFICATION_20261214.md`) |
| Private material beyond the Developer Preview | The private `development/v10_firmware` differs from the public tree only by the stock-derived `shared_f1c100s/src/lcd_init_seq.c` (excluded from the public archive), an older Makefile/extractor, and build output. There is **no newer private standalone reconstruction**: the public `v10_firmware` (≈1,242 lines) *is* the latest Track A baseline. The rest of the private tree is the frozen candidates, recovery material (R1), third-party decompilations under `work/`, and community/distribution bookkeeping. |
| R9 work | `v10-r9` branch: see `docs/R9/V10_R9_REPORT.md` |

## 2. V9 baseline (skysurf) — what was and was not accessible
* **Joint plan:** `DSO2512G_JOINT_DEVELOPMENT_PLAN.md` was not found in the connected folder or in past chats, so the four J00 file layouts here are my own reading of the assignment text (13 subsystems × 7 evidence dimensions, one CSV). If the plan prescribes different columns, the CSV regenerates trivially.
* **V9 repository:** `github.com/skysurf/DSO2512G-V914-Firmware` is private and this session has no credentials (`WebFetch` and `git ls-remote` failed). **Revision/hash: not identified. R19, R20 and R21 were not accessible.** The V9 side of this audit is limited to the locally held skysurf material:

| Archive | SHA-256 (first 16) |
|---|---|
| `DSO_V914_offline_R02.zip` | `d0f334e1f9d4b46b…` |
| `DSO_V914_offline_R04.zip` | `450422c2887e0084…` |
| `DSO_V914_hardware_review_2026-12-14.zip` (photos/continuity notes only; no firmware source read) | `45b44780ad10e91b…` |
| R05–R12 | only through the maintainer summaries in `docs/history/UPSTREAM_R05_R12.md`; archives not held |

Consequences: all statements about V9 below come from those summaries and R02/R04 `lcd_model.c`; V9 FPGA, acquisition, trigger and calibration code was **not** inspected. V9 findings therefore informed V10 only through the facts already recorded in `docs/` (little-endian reads, 0x7D0 increment, 0x1800 wrap, reg 0x0F poll, parallel GPIO bus, 81-event LCD table).
* skysurf's repository is treated as read-only; nothing was copied from it. R02/R04 carry no licence: evidence only.

## 3. Scope of the R4.1 "byte-for-byte" result (verified by reading `VERIFICATION_R4_1.md`, `BASELINE_VERIFICATION_20261214.md`, the patcher and the R4.1 review ZIP)
| Claim | What it actually establishes |
|---|---|
| Frozen R1 recovery candidate = donor in SPL (0–0x3000), header and the entire application body (0x30000–0xCE400), zero differing bytes | The *stock executable* we hold equals the donor's. It is an equality of **binary inputs**, not a reconstruction. The 38,400 other differing bytes are unit data/calibration/ID regions (0x00F000–8, 0x2B0000–0x2B2000, 0x2F2000–0x2FC800) and must not be copied between units. |
| Patcher apply/revert restores the original image byte-for-byte; Gen3 patch verifies byte-exactly | The *modified-stock* tooling is reversible and deterministic. The result still **contains the entire stock application**. |
| "Reconstructed" C sources (`v10_firmware`, `reconstructed_firmware/gen3_pcb1011`) | **No artifact reproduces the stock application from independent source.** Maintainable source covers: the LCD/PIO/timer/SPI/UART/PWM drivers, acquisition-plan arithmetic, the FPGA sample reader, and (Track B) a 4,280-byte USB CDC extension that hooks into stock. Stock has ≈800 functions (782 ARM, 18 Thumb); the function register lists 34 (pre-R9) of which 20 are marked reconstructed. Everything else (UI, measurements, calibration, settings, FAT/MSC, power, USB stack) exists only as the stock binary. |
Byte-identical reproduction of the stock application from source has **not** been achieved and was never claimed by the R4.1 documents; "byte-for-byte" refers to the baseline equality and the patch round-trip.

## 4. Frozen items check
No frozen file was modified. `main`, the tag and the public archive are as above; the stray `unicorn` wheel accidentally downloaded into the repository folder during analysis was deleted (untracked, never committed; deletion enabled for that folder by the Operator's approval).

## R10 correction (2026-12-20)
Resources re-searched for R10 and again NOT found: `DSO2512G_JOINT_DEVELOPMENT_PLAN.md`; any skysurf V9.14 repository or archive newer than R04. Locations checked (names only, no deep reads): connected folders `2026_06_Home_lab_electronics` and `DSO2512G-Firmware` (depth <= 3, excluding `work/`), `~/Downloads`, `~/Desktop`, `~/Documents`, `C:\GitHub`, `~/source/repos`. Only the R02/R03/R04 zips, the hardware-review ZIP, `firmware_reverse_engineering_all_files.zip`, `README.md` and `development/` exist under `files_dso/`. The V9 revision therefore remains unidentified beyond the archive hashes above; the four J00 files stay "my reading of the assignment" and are NOT aligned to the plan. To close this: place the plan file and the V9 repo archive (with its commit id) in a connected folder.
Baseline for R10: branch `v10-r10` from `v10-r9` (`0a0a2dd4bed1a315ab3ab9552f8e5450e61a2023`); `main` and the R8.1 tag unchanged.

## R11 note
Plan and V9 repo still not supplied; baseline for R11 is `v10-r11` on `v10-r10` (a1edaa0). J00 files remain unaligned to the plan.

## R12 note
Plan and V9 repo still not supplied; R12 baseline v10-r11 (4f271c4).
