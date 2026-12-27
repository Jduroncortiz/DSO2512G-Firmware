# FW-DEV-01 calibration and voltage-conversion investigation (CAL-01)

**Scope.** `COMMUNITY_RESEARCH_BACKLOG.md` CAL-01 (fpv191): voltage errors that depend on vertical position, V/div, Time/div, channel combination and polarity. This report traces the stock (V2.0.5-III) and native conversion paths **statically** and with host arithmetic. **No physical measurement exists. Stock-algorithm equivalence is not accuracy.** No empirical correction table, calibration constant or hardware assumption is introduced. Tags: S stock identified, R reconstructed, H host-tested, I inference, U unknown.

## 1. The conversion chain (stock, and what native reproduces)

| Step | Stock | Native | Evidence |
|---|---|---|---|
| ADC byte → code | unsigned byte, `v = byte − 128` (offset binary); clip flags when stat min < 6 or max > 250 | same (`meas_stock.c`, `wf.c`) | S, H |
| Code → µV | step `lr = vdiv/25` (signed, truncating), V = `lr·v − pos` | same | S, H |
| Position `pos` | `s[0x58]`/`s[0x98]` (run) or `s[0x80]`/`s[0xC0]` (stop); derived in `0x800070F8` as `vdiv·off/25`, clamped ±127 codes | `acq_derive.c` | S, H |
| Gain | per-mille word `s[0x7C]` (A) / `s[0xBC]` (B), accepted 900..1100 on settings load, else 1000; **applied after the subtraction** and by **different fixed divisors per statistic** | same | S, H |
| Statistics | `0x80006AD4` (max/min/avg/rms), `0x800061AC` (TOP/BASE), `0x800066C8` (time) | `meas_stock_volts_n`, `meas_stock_topbase`, `meas_stock_freq` | H (215,003 + other checks) |
| Probe ratio | display formatter `0x8001A600`, ×10/×100 | `pmul` in `app_view.c` | S, H (display only) |
| Analogue position | `fe_offset_value`: `val = pos·(100000/vdiv)` (vdiv<100000) or `pos / (vdiv/100000)`; times calibration gain **per sign of pos** (`cal[0x80/0x84]` positive, `cal[0x88/0x8C]` negative; per mille); plus per-range offset `cal[4·idx]` (default 990000 µV); 12-bit DAC word `val·4096/3,300,000`, clamped 0xFFF | `frontend.c` (`fe_offset_value`, `fe_dac_word`) | S, H |

Two independent gain sets exist and are never combined by software: the **measurement** gain (settings image, `s[0x7C]`/`s[0xBC]`) and the **DAC position** gains (calibration record at flash `0x2B1000`). The calibration record's offsets and gains only move the analogue baseline; they never enter the measurement arithmetic (R13/R15 statement stands).

## 2. Findings

### F1 — Inconsistent gain divisors between statistics (software, stock, confirmed)
For the same signal the stock engine returns, with the default gain 1000 (host run of the stock-equivalent code, `tools/cal_readout_factors.c`, any V/div, any position):

| Statistic | Factor on the ground-referred value |
|---|---|
| MAX, MIN, PKPK | 1000/1010 = **0.9901** |
| AVG | 1000/970 = **1.0309** |
| TOP, BASE | 1000/1000 = 1.0000 |
| RMS | **no gain applied at all** (square root of the mean of `(lr·v − pos)²`) |

So the same waveform reads 0.99× (peak values), 1.03× (average), 1.00× (TOP/BASE) and 1.00× (RMS): up to **4.1 %** between AVG and MAX (1010/970). Because the gain is a single per-mille word, **no choice of gain makes all statistics consistent**: raising the gain to 1010 corrects MAX/MIN and moves AVG to +4.1 %. This is a plausible mechanism for "the stock calibration cannot compensate adequately" (the stock "gain calibration" mode `0x8001C1A0` can only change this one word). Whether the divisors 1010/970 are deliberate empirical trims is **U**. The native firmware reproduces them **on purpose** (equivalence); changing them would be an invented correction. **Classification: confirmed stock software property; no native defect.** Position-independent in ratio, hence by itself not the full CAL-01 symptom.

### F2 — Dead-bands and sentinels near zero (software, stock, confirmed)
After the arithmetic the engine forces results: all of MAX/MIN/PKPK to 0 if both lie within ±vdiv/4 of ground (±0.25 div); AVG/RMS to 0 within ±vdiv/50 (±0.02 div; ±0.25 div when PKPK ≤ 1); PKPK to 0 when the code span is < 10; and `1` as a "clipped" sentinel when stat min < 6 or max > 250. A small DC level or ripple therefore reads exactly 0 and then jumps to a real value: apparent nonlinearity at small amplitude/near ground, V/div dependent because the bands scale with V/div. **Confirmed stock behaviour (H).**

### F3 — TOP/BASE are 2-code histogram bins (software, stock, confirmed)
`0x800061AC` counts samples equal to `lvl` or `lvl+1`, stepping by 2 from a start level derived from the signal span, and reports the bin's lower edge. The reported TOP/BASE is therefore off by 0 or 1 code depending on parity of the start level, i.e. on the signal amplitude (host run: −1 code on TOP for a 40/−30-code square wave, 0 on BASE). One code is 1/25 division: a **constant absolute error in codes whose relative size depends on vertical position** (−2.5 % … +10 % of the ground-referred value in the host run for positions 0 … +50 codes, −1.1 % at −50). **Confirmed stock behaviour (H); quantisation, not a conversion bug.**

### F4 — Native fallback readout ignored the vertical position (software, native, **fixed**)
`meas_nominal()` (R14, independent implementation) computed `V = lr·(code − 128)` — referred to the **screen centre** — whereas the stock engine measures `V = lr·(code − 128) − pos`. The LCD falls back to this readout whenever the stock engines are inactive but the native statistics are valid (for example the CH-A item mask is zero, or zoomed). With a non-zero vertical position the fallback was wrong by exactly `pos` (up to ±8 V at 1 V/div): a **position-dependent, polarity-dependent error independent of the analogue front end**. **Fix (this branch):** `meas_nominal_pos()` subtracts `pos` (`s[0x58]` run / `s[0x80]` stopped, the same field the stock engine uses) for MIN/MAX/AVG/RMS; PKPK and AC-RMS are unchanged; `pos = 0` reproduces the previous results bit for bit. RMS with `pos ≠ 0` uses exact 64-bit arithmetic. Deviation from factory behaviour: none (factory has no such fallback); the fallback still applies **no gain and no probe ratio** ("NOM" label) and is not claimed accurate. Test: `tests/test_r14_meas_host.c` against a double reference (17,451 checks, 0 failures). The stock-equivalent path (used by default and by `#MEAS`/`#WAV*`) was never affected.

### F5 — Position DAC quantisation (software arithmetic, stock, confirmed; physical effect I)
One position step (one ADC code) is `lr·(100000/vdiv)` = **4000 µV at the DAC** for every V/div (vdiv<100000; the same by the `/q` branch above), the DAC LSB is 3,300,000/4096 = 805.66 µV, i.e. **4.965 LSB per code**. The DAC word is truncated, so the realised shift differs from the nominal by up to ±1 LSB = **±0.2 code ≈ ±0.8 % of one division**, a sawtooth in position that the measurement (which subtracts the exact nominal `pos`) does not know about. In volts the error scales with V/div (±4 µV at 500 µV/div, ±80 mV at 10 V/div). It depends on position and V/div exactly as reported. Assumes the analogue chain realises the nominal 1:1 DAC-to-input relation (**I**); the true relation requires the unit's calibration record and a reference (**not available**).

### F6 — Piecewise calibration gain by position sign (software arithmetic, stock, confirmed; physical effect I)
`fe_offset_value` selects the positive or negative per-mille gain from the **sign of `pos`**. If the two gains differ the DAC transfer has a slope discontinuity at zero position; a position of +4 div with gain 1050 shifts the baseline 5 % (0.2 div) more than the measurement assumes. Whether this is a *defect* or the intended compensation of an asymmetric analogue chain is **U**: it is the only place calibration enters, so it is the designed compensation point, and its correctness cannot be judged without the (private, per-unit) calibration record and a reference.

### F7 — DAC offset wrap (software, stock, confirmed; unreachable with valid inputs)
`*out = (uint32)val + cal[...]` is unsigned 32-bit. If `val` is negative and larger in magnitude than the per-range offset, the sum wraps to ≈4.29e9 and the DAC clamp turns it into **full scale (0xFFF)** instead of 0. Under the stock position limit (±8 div; `ctl_pos_limit_uv`) and the default offset 990,000 µV (or plausible records with gains 900..1100) the sum stays within 110,000..1,870,000 µV, so the wrap is **unreachable**; it is reachable only if a calibration record with out-of-range offsets is accepted: `nvm_cal_load` validates the gain words only (500..1500) and takes offsets unchecked, exactly like stock. **No change made**: altering this arithmetic would deviate from stock without physical evidence and its stock-equivalence vectors cannot be re-run here. Recommended narrow follow-up (roadmap): range-check the offsets at load with a default fallback, or saturate at 0, validated against the local vectors.

### F8 — Trace-code symmetry
Offset-binary decoding gives codes −128..+127 (not symmetric about zero by one code). Clip thresholds 6 and 250 are the stock ones. No truncation or saturation bug found in `meas_acc.c`, `acq_derive.c` (step `lr` is exact because all 14 table entries are multiples of 25) or `wf.c`.

### Related: STOP/SINGLE position reference (skysurf hypothesis, `single_investigation/`)
The stock measurement body selects the position pair by `s[0]`: `s[0]==0` (STOP) uses the **latched** pair `s[0x80]/s[0xC0]`, non-zero (RUN, SINGLE) the **live** pair `s[0x58]/s[0x98]`. The native code uses the same selector in both the stock-equivalent path (`stock_meas`) and the F4 fallback. V10 latches at SINGLE entry (so a position change after SINGLE entry does not alter a completed SINGLE measurement until the next recomputation); skysurf's reported V9 stale-reference mechanism does not apply to the native V10 code. No hardware confirmation exists.

## 3. What each dependence in CAL-01 maps to

| Reported dependence | Software explanation found | Confidence | Not decidable offline |
|---|---|---|---|
| Vertical position | F4 (native fallback only), F5 (DAC quantisation, ±0.2 code), F6 (sign-dependent gain), F3 (TOP/BASE bin) | F4/F3/F1 confirmed in code; F5/F6 arithmetic confirmed, physical size **I** | real DAC/ADC transfer, calibration record |
| V/div | F5, F2 (bands scale with V/div), range-dependent offsets `cal[4·idx]` | arithmetic confirmed | per-range analogue gain/offset |
| Polarity | F6 (gain by sign of pos), F2/F3 around zero | arithmetic confirmed | analogue asymmetry |
| Time/div, channel combination | none in the amplitude path. Time/div changes the sample source (envelope, resampled, normal-sample) and CH-B halves the sample rate; amplitude arithmetic is identical | – | FPGA decimation/peak detect, ADC interleave, front-end settling (**hypotheses**, no evidence either way) |
| "Calibration cannot compensate" | F1: one gain word, inconsistent divisors | confirmed mechanism | whether 1010/970 are intentional |

## 4. Separation of causes (per CAL-01 rule)
(a) analogue front end, (b) ADC acquisition, (c) FPGA processing: **hypotheses only**, not accessible. (d) calibration arithmetic: F1, F5, F6, F7 above. (e) measurement algorithms: F1, F2, F3 (stock) and F4 (native, fixed). (f) display-coordinate conversion: native layout is its own (`app_view.c`, 160-px/8-div); the stock trace row = `255 − code` with envelope shrink (`wf.c`) was checked and reproduces the code exactly, no scaling loss at the code level.

## 5. Reproduction
`cc -I v10_firmware/shared_f1c100s/include v10_firmware/tools/cal_readout_factors.c v10_firmware/shared_f1c100s/src/meas_stock.c -lm && ./a.out` prints the F1/F3 ratios. F4 test: `make hosttest-r14meas`. Equivalence of the stock-derived code is covered by the existing `hosttest-r15meas` (needs private vectors).

## 6. Not done, by design
No correction table, no change of 1010/970 divisors, no gain or offset constant, no change to the DAC arithmetic, no hardware access. The next evidence step is Operator-authorised and physical: a calibrated DC source swept over position and V/div, with the unit's calibration record read back (`HARDWARE_QUALIFICATION_MATRIX.md`).
