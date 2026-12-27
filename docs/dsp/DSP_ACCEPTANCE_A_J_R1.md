# DSP Acceptance Scenarios A–J, R1 (corrected)

Supersedes `FW_INT_01_DSP_ACCEPTANCE_SCENARIOS.md` (FW-INT-01, target `373f5c86…`). Corrections are listed per scenario.
All expected values are derived from the exact discrete record (the code array actually produced), never from a continuous curve.
The firmware was **not** changed to satisfy these expectations; every expectation below was checked against the source in `dsp.c`, `app_dsp.c` and `dso_proto.c`.

## Fixed conventions used by every scenario

| Quantity | Definition (source) | Unit on the wire |
|---|---|---|
| Code | ADC byte `d[i]`, unsigned 8-bit, offset 128 | ADC code |
| Voltage (µV) | `volt_uv = (d[i]-128)*(vdiv_uv/25) − pos_uv`, probe multiplier applied (`app_dsp_chan`) | µV, probe-tip referred (math) |
| Position | `pos_uv` is the stored position word × probe multiplier | µV |
| Division step | `st = vdiv_uv/25` (µV per code) | µV |
| FFT input | Q8: `(d[i]−128)·256`, optional mean removal in 1/256 code | Q8 code |
| FFT magnitude | `mag[k] = |X[k]|/N` (the DIT stage halves at each of 10 stages) | **Q8 code** (256 = 1 code) |
| One-sided amplitude | rect: `peak_amp_q8 = 2·mag[k]`; Hann: `4·mag[k]` | Q8 code |
| Window gain CG | rect 1, Hann 1/2 (mean of the Hann weight) | dimensionless |

Division flags (`dsp_math_value`): `DIV0` when `vb == 0` (the sample is excluded from min/max, the output is 0); `DIVNEAR` when `|vb| < st` (value still computed, flagged); `valid` otherwise. `RANGE` when the quotient saturates at ±1e9 milli-ratio.

## Scenario table

| ID | Input (exact) | Setup | Expected (exact unless stated) | Correction vs INT-01 |
|---|---|---|---|---|
| **A** Identical sines | `c[i] = 128 + round(64·sin(2π·4·i/1000))`, same code on CH1 and CH2 | Both channels ON, **both POS = 0**, same `vdiv`, both 1X, raw | `A−B`: MIN = MAX = 0 and CLIP = 0. `A+B`: `= 2·volt(A,i)` for every i. `A/B`: `DIV0` count = number of i with `c[i] = 128` (computed from the record, not assumed). Every other sample = **1000** exactly (`va·1000/va`), `DIVNEAR = 0` | INT-01 said "A/B = 1000 everywhere": **wrong**, zero-code samples give DIV0. POS must be 0 or `A/B` and `A−B` are no longer exact |
| **B** Opposite-phase sines | `c_A[i] = 128 + k(i)`, `c_B[i] = 256 − c_A[i]` (symmetric about 128) | As A | `A+B`: MIN = MAX = 0 for every i (exact cancellation, requires equal vdiv and POS = 0). `A−B`: `= 2·volt(A,i)` | Added POS = 0 requirement; cancellation is exact only with symmetric codes |
| **C** Two frequencies | CH1: 4 cycles/1024 samples; CH2: 16 cycles/1024 samples, N = 1024 | Run FFT once with `fft_ch = A`, once with `fft_ch = B` (one channel per FFT) | Dominant bin = 4 (A) and 16 (B), exact, rect and Hann. `peak_amp_q8` = 64·256 = **16384** (64 code) for both windows, tolerance **±32 Q8** (see the bound note) | INT-01 said "±0 bins" and "±6/256 code"; the tolerance unit was wrong (6 Q8 is 6/256 code, too tight) and one FFT cannot show both tones |
| **D** DC input | CH1 code = 160 everywhere (+32 code); CH2 unused | Raw, POS = 0 | `#MEASX,A`: MIN = MAX = 32·(vdiv/25) µV, PP = 0, ACRMS = 0. FFT `DC=KEEP`: `mag[0]` = **8192 Q8 (32 code)** for rect, **4096 Q8** for Hann (window mean 1/2). `DC=REMOVE`: `mag[0] = 0` exactly (mean subtracted) | INT-01 wrote `32·CG` with no unit; bin 0 is not doubled (not a one-sided peak) and is in Q8 |
| **E** Division by zero | CH1 = any sine; CH2 code = 128 for all i | `M OP = DIV`, POS = 0 | `#MATH?`: STATUS = OK, `DIV0 = N`, math `N = 0` (no valid sample), output has no min/max. Magenta math trace = gap, no quotient drawn, no fault | INT-01 "DIV0 > 0" is replaced by the exact count |
| **F** Clipped samples | `c[i] = clamp(128 + round(150·sin), 0, 255)` | Raw | `#MEASX`: CLIP = count of i with c ∈ {0,255} > 0; `CLIP_LO > 0`, `CLIP_HI > 0` (FFT counters, `d==0`/`d==255`). `#MATH?`: CLIP > 0 | Unchanged in substance; now stated per counter |
| **G** Valid undecimated FFT | 64 cycles/1024 samples, `c[i] = 128 + round(64·sin(2π·64·i/1024))` | `param == 1`, N = 1024, Hann, `rate = 12 500 000 Hz` | `STATUS=OK`, `FREQ=NOMINAL`, `PEAK_BIN = 64`, `PEAK_FRAC16 = 0`. `BIN_MILLIHZ = 1e15/(80000·1024) = 12 207 031` (fs/N = 12 207.03 Hz). `PEAK_MILLIHZ = 781 250 000` (64·fs/N = 781.25 kHz) | INT-01 said `BIN_MHZ = s[0xD0]/1024·1000`: the value is correct, the name is not. The field is now `BIN_MILLIHZ` (legacy `BIN_MHZ` kept, same value) |
| **H** Invalid / decimated timing | Same sine as G | (a) `param = 10`; (b) roll; (c) partial | (a) FFT: bins valid, `FREQ=NA,TIM=UNSCALED`, **no** `PEAK_MILLIHZ`/`BIN_MILLIHZ`. WAV3: `TIMING=UNSCALED,DT_PS=NA,DEC=10`. (b),(c): DT_ERR_ROLL / DT_ERR_PARTIAL, FFT `STATUS=TIMING`, `#MEASX` refused | INT-01 wrote `TIM=UNSCALED` for FFT only; WAV3 was not covered and reported `TIMING=NOMINAL`: now corrected |
| **I** RUN→STOP retention | Any valid capture | RUN → STOP, no configuration change | `CAP` and `RESULT_ID` identical before and after STOP. No settings epoch change. `#MEASX`, `#MATH?`, `#FFT?` remain `CURRENT=1` | Unchanged. Settings epoch is not bumped by RUN/STOP (`app.c` CTL_RUNSTOP) |
| **J** Settings invalidation | Valid stopped capture | Change coupling: `#CPL,A` | Settings epoch increments. `#CUR?` NAVAIL becomes non-current, `#MATH?` and `#FFT?`: `CAPVALID`/`CURRENT` = 0 and `RESULT=NA`. No stale result reported as current | INT-01 named `#CPL,A` correctly (`dso_proto.c:309`) |

## Q8 and FFT tolerance bound (scenario C, G)

Each of the 10 DIT stages rounds its butterfly outputs to ±1 LSB of the 16-bit Q8 array, and each stage halves the data, so the propagated error in `mag[k]` is at most about 10 LSB of Q8 for N = 1024. The host test `hosttest-r25-nav` already measures the real error against an independent double DFT of the same record (`max err 6.000` for the current 1024-point case, bound `< 12.0`). The ±32 Q8 tolerance above is therefore conservative. Off-bin tests must use the scalloping expectation in the next section, not this tolerance.

## Off-bin frequency (added: required by R1 §3)

Input: 4.5 cycles/1024 samples (between bins 4 and 5), rect window.

- The energy splits between bins 4 and 5. The largest bin is 4 or 5 (both equally likely by symmetry, so accept either).
- The one-sided amplitude `peak_amp_q8` is **below** the true amplitude (64 code = 16384 Q8) by the rect scalloping loss. For a half-bin offset the rect loss is `|sinc(0.5)|` ≈ 0.637, so expect `peak_amp_q8 ≈ 0.637·16384 ≈ 10 430 Q8`. The firmware does not correct scalloping (`dsp.c` comment), so the test asserts **the loss is present and bounded**: `0.60·16384 ≤ peak_amp_q8 ≤ 0.67·16384`.
- Hann: scalloping loss at half a bin is ≈ 0.85 of the bin-centred value. Expect `0.80·16384 ≤ peak_amp_q8 ≤ 0.90·16384`.
- `PEAK_MILLIHZ` is not asserted to an exact value, because `peak_frac16` is only a parabolic estimate. Expected: `PEAK_MILLIHZ` lies within ±1 bin (±12 207 031 milli-Hz) of 4.5·fs/N = 54 931 640 milli-Hz.

## Corrections, in one list

1. POS = 0 is a precondition for A, B, C-cancellation and E (not stated in INT-01).
2. A/B: zero-code samples are DIV0, not 1000. The expected DIV0 count is taken from the record.
3. DIV0, DIVNEAR and valid are three separate outcomes (`dsp_math_value` flags).
4. FFT amplitude tests use bin-centred tones (C, G); off-bin tones have a separate scalloping test (above).
5. Q8 units are stated for every FFT figure (`peak_amp_q8`, `mag[k]`, DC bin).
6. Rect and Hann normalisation: `peak = 2·mag` (rect, CG = 1), `4·mag` (Hann, CG = 1/2); DC bin is not doubled.
7. Expected values are derived from the exact record (A: zero-code count; B: symmetric codes; D: 32 code).
8. Field names: `BIN_MILLIHZ` / `PEAK_MILLIHZ`; legacy names kept (see protocol document).

## Verification status (stated plainly)

- The existing host suites pass with these firmware changes (`hosttest-dsp` 572 checks, `hosttest-r25-nav` 3677 checks, `hosttest-r16` 7081 checks, `hosttest-wfdiff`, `hosttest-r21-app`, `hosttest-r22-app`).
- A dedicated host test that implements **each of A–J as its own case** has **not** been written in R1. Scenarios A, D, E, G, H, I and J have partial coverage in the existing suites (for example the FFT double-DFT check, the WAV3 timing cases and the retained-capture checks). Scenarios B, C (two-tone) and the off-bin test are specified here but not yet automated. They are listed as remaining work in the defect register.
