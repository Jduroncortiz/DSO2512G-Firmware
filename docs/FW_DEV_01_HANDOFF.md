# FW-DEV-01 technical handoff report

Native firmware completeness and functional advancement. **Offline only. No physical oscilloscope access, no flash operation, no physical qualification claim. Firmware V2.0.5-III (stock) is distinct from PCB V10.1.1-III.** Stops at the FW-DEV-01 technical review gate; not merged, not released.

## 1. Result
Branch `feature/fw-dev-01-functional-completeness` from `origin/develop` `591746c9cf0dbb9033dec453825698b6d98a0301`.
* **Zoom-window pan** (`CTL_ZPAN`, USB `#ZPAN,+` / `#ZPAN,-`). Late in the work the stock writer was found by static read of key handler `0x800145B8` (logical keys 6/8, also moving the horizontal position when zoom is off): step `tbz*1000/10` ps (`/25` while `s[0x140]==1`), clamp `±(main−tbz)*6000`. The first native step (a whole division) was ten times too large and was corrected to the stock value. RUN only; stopped-ring re-read is not established.
* **CAL-01 F4 fixed**: the native fallback readout was not ground-referred; `meas_nominal_pos` corrects it (bit-identical for position 0).
* Other CAL-01 causes (F1–F3, F5–F7) are stock behaviour or unreachable and are documented, not changed.
* Documentation: coverage matrix (63 functions), calibration report, emulator hardware interface, V9/V10 findings, roadmap, protocol and inventory updates; `tools/dso_pc.py` knows `ZPAN`; analysis helper `v10_firmware/tools/cal_readout_factors.c`.
* **Not implemented, with reason:** cursors, math/FFT, reference waveforms (no stock evidence found), stopped-state pan/zoom (re-read not established), physical key assignments (instrument needed).

## 2. Build and sizes (xPack GCC 14.2.1-1.1)
| Build | .bin B | .elf B | text | bss | SHA-256 |
|---|---|---|---|---|---|
| R25-R1 Standard (reproduced) | 95,884 | 137,808 | 95,884 | 66,540 | `be175b31955efeea8025c774f6d10ee9dfbd61fd98f6a57218a668d1c598b80b` |
| R25-R1 DIAG (reproduced) | 96,160 | 138,240 | – | 66,556 | `b25a9bb0d543ecbd10e8f4a1d31a3b0b8c8e277139e1aa5020e5c9458548aeac` |
| **FW-DEV-01 Standard** | 96,968 | 138,952 | 96,968 | 66,540 | `58533506411fdafc878651e82dd50f6ac5daa91dd7f34f5cddd5f9bf44857824` |
| **FW-DEV-01 DIAG** | 97,244 | 139,384 | 97,244 | 66,556 | `8dd6459bf369f5cc4a180545c566fde87b576fa1fdb9e2cc750192bf8735010f` |

Memory impact: +1,084 B flash text, BSS unchanged, `.data` empty; main stack bound 3,056 B vs 4,096 B SVC stack (unchanged). The image remains far below the `0x140000` slot limit. Frozen R8.1 and R25-R1 artifacts were not touched; baselines reproduced exactly from the base worktree.

## 3. Functional change versus R25-R1
1. New menu item 19 `Z PAN*` and `#ZPAN` (additive, PROTO=2, `#CAPS` lists it).
2. Fallback measurement (MIN/MAX/AVG/RMS) now referred to ground using the live (RUN) or latched (STOP) position `s[0x58]/s[0x80]`; PKPK and AC-RMS unchanged. With position 0 results are bit-identical.
3. Nothing else changes: acquisition, flash (read-only), USB protocol otherwise, boot sequence.

## 4. Offline verification (run on the final tree)
Tiers 1, 2 and 3 and `hosttest-r23-app` were re-run on the final tree (after the pan-step correction); the other stock-input tests cover code paths this change does not touch and were last run before it.
| Check | Result |
|---|---|
| Tier 1 / Tier 3 | 16 / 5 passed, 0 failed (final tree) |
| Tier 2 (public) | 6 passed, 22 skipped (final tree) (vector/stock dependent, never counted as passes) |
| `hosttest-r23-app` (after correction) | 131 checks, 0 failures |
| `hosttest-r14meas` | 17,451 checks, 0 failures |
| other stock-input host tests (`hosttest`, r5, r13app, r23-interp, r23-pwrkey, r24-norm, r24-freq) | all pass (untouched code paths) |
| stock-equivalence `r20-zoomauto` | 2,164 checks, 0 failures (untouched `zoom_key` path) |
| Static: stack bound, `undef`, `undef-app` | OK |

## 5. Unresolved and risks
* The key-6/8 handler was read statically, not Unicorn-checked; direction mapping and RUN-only restriction are native choices.
* Physical keys, stopped-state pan, cursors/math/FFT, key 9 / `s[0x130]`, FPGA readiness semantics remain open (`FW_DEV_01_ROADMAP.md`).
* Stage 4 independent-disk backup and the permanent Windows workspace transition remain pending (same-disk ~99 % full); no cloud upload of private material.
* USB VID/PID `0x0483:0x5740` distribution question unchanged.

## 6. Recommended next assignment
FW-DEV-02: Unicorn equivalence of `0x800145B8`, then STOP-state horizontal position (`s[0x28]`).

## 7. Checkpoint and inventory
See the delivery note for the commit list and the bundle hash. Pushing is the operator's step; the sandbox never pushes.
