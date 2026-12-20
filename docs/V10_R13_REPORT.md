# V10-R13 report — native waveform rendering, measurements and calibration

**EXPERIMENTAL — NOT PHYSICALLY VALIDATED.** No hardware, flash or FPGA access took place. Evidence tags: S stock fact, R reconstructed, H host/ARM-model tested, I inference, U unknown.

## 1. Baseline and results
- Baseline: branch `v10-r12` @ `161f44e` (27,848 B app). Branch `v10-r13` (cumulative, unpublished, never pushed).
- Checkpoints: `244ad43` (read-only SPI0 NOR driver, settings/calibration retrieval), `a07eabe` (native waveform pipeline), `af3d205` (app integration + renderer), final R13 commit (measurement summary, front-end gate, maps, this report; see `git log v10-r13`).
- `main` (`6461034d…`), tag `v10-developer-preview-r8.1` and the frozen R8.1 hashes are unchanged (re-verified at the end).
- Build: `make all undef-app` → "no undefined symbols"; `out/v10_app.bin` SHA-256 and size are listed in section 11. `lcd_bringup.bin` (`00fbd7c2…8cdb`) and `g3_ext_full.bin` (`09262f5b…`) unchanged.

## 2. Waveform pipeline (S/R/H)
| Stock | Native | Finding |
|---|---|---|
| `0x80011B34` envelope read-out | `wf_cols_from_maxmin` | 2 passes of 2 B/column (min,max); channel mapping by s[2], s[1]==5 and byte `0x801F1390` (S) |
| `0x80007DF8` (+`0x8001C42C`/`0x8001331C`) | `wf_cols_from_buffer` | per column n=f2u(k·fm)−f2u((k−1)·fm); n≤1 copy, else unsigned byte min/max; **no interpolation**; start f2u(E0·fm)&0xFFFF (S) |
| `0x8001237C` | `wf_rows` | spike filter, only when E2−E0≥50 |
| `0x8001204C` | `wf_rows` | STOP-mode vertical offset (s[0x88]/s[0xC8]) with clamp [1,254]; envelope shrink by span; continuity clamps; row = 255−code |
| `0x80012200`/`0x800222A0` | `build_waveform` | source: envelope if s[0xEF]==0 && s[0xF4]==0, else buffer decimation |
Display records (A `0x801B25C0`, B `0x801B2A76`): 300 columns of row_lo/row_hi/raw max/raw min. Far-more-samples-than-columns is handled by stock decimation above (min/max per column), not by a generic algorithm. Verification: 1200 vectors (500 rows, 400 decimation, 300 envelope) execute the original stock routines in the Unicorn ARM model and match bit-exactly; 2864 checks, 0 failures. Not reconstructed: the stock LCD drawing routine, the stock voltage/time axis scaling, flat-line animation `0x80011D7C`, display fetch `0x80010720` (documented, not integrated).

## 3. Renderer (native)
`app_view.c`: 12×8 graticule (25×20 px divisions, 300×160 plot), CH-A (yellow) / CH-B (cyan) traces as per-column vertical segments from the stock rows, trigger marker, timebase text, raw volts/div words, source (ENV/BUF), settings/calibration provenance, "RAW CODES, NOT CALIBRATED", raw min/max/pk-pk/avg/RMS/AC-RMS. **Layout, colours and the marker position are native choices (the stock LCD mapping was not recovered).** Trigger marker = tail/fm columns (I). µV/div for s[0x90]/s[0xC8-word] is an inference (I; 25 codes per division is consistent with the `/25` in `0x80006AD8`). A waveform is drawn only when `wf_valid`; otherwise the plot shows "NO VALID WAVEFORM"/"WAITING FOR TRIGGER". `wf_valid` is cleared before every capture and set only after complete transfers; failures leave it 0 (tested with a fake framebuffer decoding the 0x2A/0x2B/0x2C window stream).

## 4. Roll
The R12 roll state machine drives the partial window (E0>0). The R13 read-out in roll uses the hardware envelope path. **That the stock roll read-out is the envelope read is an inference (I)** (a partial window only makes sense with it); FPGA behaviour was not invented. Freshness: `roll_steps`/`wf_frames`; each roll step rebuilds from a complete envelope read or leaves `wf_valid=0`.

## 5. Measurements
- `0x80006AD8` (S): first loop reconciles exactly with the R9 `meas_acc` (sum of code−128, 64-bit Σ((code−128)·⌊s[0x90]/25⌋ − offset)², min/max → `0x8009E350+6..0xC`). The tail uses a 64-bit divide (`0x800005D0`), soft-float double and constants 1010, 970, 1e4, 1e6, 1e8, 2e9 and writes a result struct (+0x00/+0x20/+0x28/+0x30/+0x38). **No `b`/`bl`/literal reference to `0x80006AD8` exists in the 648,160-byte image: it is unreferenced there (S)**, so its role is unproven (possibly dead or called from outside this image).
- `0x800061AC` (histogram level detector) and `0x800066C8` are called from the `0x80017748…0x80017AB8` routine; `0x800064E0` from `0x80010648`, `0x80013478`, `0x800134A8`. Not reconstructed.
- Frequency, period, duty cycle: **no stock routine reconstructed — not implemented** (U).
- Implemented (native, NOT stock rounding): raw-code min, max, peak-to-peak, average, RMS and AC-RMS of the CH-A buffer, integer truncating arithmetic, labelled as codes. Not presented as physical quantities. DC = average (codes).

## 6. Read-only SPI0 NOR driver
`nor_ro.c` (S read path, H trace-equal to stock for init and 60 reads incl. >64 B chunking). The only opcode in the module is `0x03` with a 24-bit address built in a private buffer; there is no write-enable, program, erase or status-register code and no path to build one. Bounds `0x400000`, bounded waits (budget), explicit errors (−70 range, −71 transfer, −72 init), CS always released. Stock `0x80020AA8` (sector erase) and the save routines `0x8001B708/0x8001B788` are **not** reproduced. The stock ready check would query RDSR only when the cached busy flag is set (never in a read-only firmware).

## 7. Settings retrieval
Flash `0x2B0000`, 345 B, valid iff blob[0x158]==0x63 (S). Valid: loaded with stock fixups and R11 derived parameters recomputed. Invalid marker: stock default settings **and** stock-default calibration (as `0x80012EBC`), **without** the stock write-back. Read failure: the app stays gated in NO_CONFIG with `nvm_err` set (never silently accepted).

## 8. Calibration (S/R/H, units I)
Loader `0x8001AEE8` (the literal pool word at `0x8001B020` is the flash address `0x2B1000`; it is not a code routine): 142-byte record → 2×14 signed 32-bit offsets (cal 0x00/0x38), 14 trim bytes (0x70), four gain words (cal 0x80/84/88/8C). Only check: word 0x80 in 500..1500; otherwise ALL tables reset (offset 990000, trim 0, gain 1000). No checksum. Units (I): offsets µV at the DAC output (990000 = 0.99 V bias), gains per-mille (1000 = ×1.000). Status classes in the app: DEFAULT_SETTINGS (stock defaults after invalid marker), DEFAULT_INVALID (record failed the range check), RECORD_UNVERIFIED (passed only the single check — *plausible, not verified*), READ_ERROR; "uncalibrated raw" is always the display state. Reg 0x1A reads the fixed byte cal[0x78] (S). Auto-zero routines `0x800081DC`, `0x800082C8`, gain writers `0x8001BCC4` regenerate calibration and are **deliberately not implemented**. cal[0x7E..0x7F] preserved, unresolved fields kept.

## 9. Front-end uncertainties (shift word at `0x8009E2E0`)
Writers found by literal-pool search (S): CH-A bits 8..12 (`0x800125D0`), CH-B 17..21 (`0x80012624`, clears bit 17 too), bit 16 (`0x80012914`), bit 17 alone (`0x80012678`, caller `0x8001384C`), bits 13/22 set by `0x800124E8` (from `0x80018168` with s[0x154]/s[0x155]) **only when s[1] is 6..9**, cleared by `0x800125A0` at init, and bits 0..7 = key-matrix drive of `0x80012698` (walking zero on 9 steps, restored to 0 after each scan). Bits 14, 15, 23: no writer in the image (initial RAM value assumed 0: I, not proven). Native: supported modes are s[1] ∈ {1,4,5}, for which stock never drives 13/22; modes 6..9 are now **refused** by `app_frontend_apply` (`APP_ERR_GATED`). Bit 17 is not driven natively (gap), no new hardware writes were added, the readiness gate is unchanged otherwise.

## 10. UI dependencies (documented only)
Key scan `0x80012698` (shift word bits 0..7 + PD11/PD12 at `0x01C2087C`, returns `(row<<3)−8+col`), state machine `0x80012760` (byte `0x8009E2D8[0]`, timer `0x801828F8`, helpers `0x8000979C/0x800097C0`), second state machine `0x8001A1F0`. Controls were not implemented.

## 11. Verification
Suites run after the final change (all 0 failures): `hosttest`, `-r5`, `-r9` (929,951), `-r10`, `-r12` (front end 56,451; trigger 23,670; app 24), `-r13` (1,692), `-r13wf` (2,864), `-r13app` (24), `arm_build hosttest-g3`. Offline equivalence is not physical behaviour. Hashes: see `SHA256SUMS`-style list at the end of this file.

## 12. Blockers and physical validation requirements
- J00 plan/skysurf repo: unavailable (already recorded).
- Needed on hardware (not authorised): SPI0 read of `0x2B0000`/`0x2B1000` on a real unit; real FPGA envelope/roll read-out; trigger marker position; volts/div units; stock LCD mapping; stock measurement tail, frequency/period; key scan and bit 17/14/15/23 behaviour.

## Hashes (final R13 build)
- `v10_app.bin` 33,284 B, SHA-256 `aa4357bd70833a38b14bf326ad988291c1d599baf68fdc935e9ae96355fca19f`
- `lcd_bringup.bin` `00fbd7c28235eca747ee7d5a31c5c06ab5aced7a5c5bf98755ab753790f58cdb` (unchanged)
- `g3_ext_full.bin` `09262f5b4596deef39828116142973cd61d9f85332804d2c9095fcf0b61a5efc` (unchanged)
- stock body (input only) `34ea72acf71454fb8a9170666cfd148e84dbccf53305fc79a118c25b59f6be9a`

## Erratum (R14)
Section 5 and the function map state that `0x80006AD8` is unreferenced. This was wrong: the function begins at `0x80006AD4` (`push {r0-r3}` before the push at `0x80006AD8`) and is called at `0x80017710`, `0x800177F8`, `0x80017908`, `0x80017A18`. See `docs/V10_R14_REPORT.md`, section 2.
