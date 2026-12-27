# FW-DEV-03-R1 defect-resolution register

Status key: **Fixed** = source changed and host-verified here; **Fixed, pending device** = needs Windows ARM build and/or screenshot or emulator confirmation; **Open** = not resolved in R1.

| ID | Finding | Resolution | Verification here | Status | Remaining |
|---|---|---|---|---|---|
| DEFECT-04 | `#CUR?` emitted `NAVAIL=` twice (`dso_proto.c:136–137`) | Duplicate line removed; meaning and other fields unchanged | `hosttest-r25-nav`: `nav_count(txo) == 1` after **every** `#CUR?` send (5 states in the existing sequence). Test is new in R1 | Fixed | ARM build |
| DEFECT-03 | Trigger header started at x = 150 with up to 35 characters (210 px, logical end x = 360). `gfx_char` silently drops glyphs past x = 320, so the header is cut | Header moved to **x = 116** (clear of the scale-2 phase text, which ends at x ≤ 112 for ≤ 9 characters). `normal` shortened to `Norm`; longest text is now **33 characters = 198 px, ends at x = 314** | `hosttest-r25-nav`: all 64 combinations of the six inputs. Logical end ≤ 320 (worst 314). Zero dropped glyphs. Reverting to x = 150 **fails** the test with 64 dropped glyph events (checked) | Fixed, pending device | **Screenshot verification by Antigravity** (see handoff) |
| DEFECT-02 | Status-area overlap (reported in the review) | **Not located**: the description is not in the R1 work order, the INT-01 folder or the repository docs. The geometry was checked: status text (35 characters at x = 4) ends at x = 214; the F/E counter starts at x = 216 | Overlap check over all rendered glyph windows in `app_view_draw` (all 64 combinations, plus the existing layout cases): zero overlaps | **Open** (cannot confirm the reported defect from available material) | Provide the original DEFECT-02 text or a screenshot; re-open if the overlap is outside the glyph windows checked |
| FFT-UNIT | `BIN_MHZ` / `PEAK_MHZ` are milli-Hz, not MHz | Explicit `BIN_MILLIHZ` / `PEAK_MILLIHZ` added. Legacy names kept with identical values, documented as misnamed | `hosttest-r25-nav`: new names present; existing `PEAK_MHZ=` check unchanged | Fixed (additive) | PC application migration |
| MATH-UNIT | Internal labels (`V`, `V2`, `RATIO`) differed from USB tokens (`UV`, `MV2`, `MILLIRATIO`) | One source: `dsp_op_unit()` returns the USB tokens. `test_dsp_host.c` updated | `hosttest-dsp`: 572 checks, 0 failures | Fixed | — |
| MATH-TIMING | `#MATH?` hard-coded `TIMING=NOMINAL` even for decimated captures | Status-driven from the inputs' `dsp_timing` status (`NOMINAL` / `UNSCALED` / `NA`) | `hosttest-r25-nav`: `param = 10` → `UNSCALED`; `param = 1` → `NOMINAL` | Fixed | — |
| WAV3-TIMING | WAV3 reported `TIMING=NOMINAL` and `DT_PS` for decimated captures; the DSP refused absolute time for `param > 1` | One rule (`dsp_timing_make`) for both. `DT_PS` only for `DT_OK_NOMINAL`. Legacy inference kept as `DT_INF_PS`. New `DEC=`, `RATE_HZ=` | `hosttest-r16`: `param = 10` → `TIMING=UNSCALED,DT_PS=NA,DEC=10`; `rate = 0` → `TIMING=NA`; valid case `DT_PS=80000` at 12.5 MHz; payload checks unchanged (3001 bytes) | Fixed | Decimation of the observed capture not established (see timing contract) |
| WAV3-PAYLOAD | Sample bytes must not change | No change to the sample path (`copy`, `begin_wave`) | `hosttest-r16` payload-length and content checks, `hosttest-wfdiff` (20000 cases, 0 mismatches) | Fixed (unchanged) | — |
| DSP-ACCEPTANCE | INT-01 scenarios A–J had wrong expectations (A/B "1000 everywhere", Q8 units, tolerances, DC bin, scalloping) | Corrected in `docs/dsp/DSP_ACCEPTANCE_A_J_R1.md`. DSP implementation **not** changed | Expectations derived from `dsp.c` source. Independent double-DFT check exists (`max err 6.0` for the current 1024-point case) | Fixed (documentation) | Automating each of A–J as its own case: B, C (two-tone), off-bin test not yet automated |
| STACK | 4096-byte SVC stack must be retained | No change to `v10_app.ld` (`__stack_bottom = __stack_top − 0x1000`) or stack code | `git diff` contains no linker or stack change | Fixed (unchanged) | `make stack-check` on the ARM build |

## Changes that are not defects but affect the PC application

- `#CUR?`, `#MATH?`, `#FFT?` and `WAV3` fields are listed in `FW_DEV_03_R1_PROTOCOL.md`.
- The label `Norm` replaces `normal` in the trigger header (a visible text change; the trigger-mode menu still shows `normal`).

## Open items after R1

1. DEFECT-02 description (see above).
2. Screenshot verification of the trigger header on the device or emulator (Antigravity).
3. Decimation of the observed capture (`DEC=` from a `#WAV3` reply).
4. Automated per-scenario DSP tests for B, C (two-tone) and the off-bin case.
5. ARM Standard and DIAG build, sizes, SHA-256 and `stack-check` (Windows SDK).
