# FW-DEV-02 — CAL-01 quantification (software arithmetic only)

**Scope and limits.** This continues `FW_DEV_01_CALIBRATION_INVESTIGATION.md`. It quantifies, against an independent double-precision reference, the effect of the *software* arithmetic items named in the assignment: gain divisors, truncation, rounding, dead-bands, TOP/BASE binning, position, probe attenuation and offset/gain. **It does not explain fpv191's whole nonlinear error** (analogue front end, DAC/attenuator nonlinearity and the physical position dependence are outside software and undecidable offline). **No empirical correction table is produced or implied.** Tool: `v10_firmware/tools/cal_quantify.c` (host-only analysis helper, not firmware). Raw output below is the unedited program output.

## Findings (all software, stock-equivalent unless noted)
1. **Gain word × fixed divisors.** MAX/MIN/PP are scaled by `gain/1010`, AVG by `gain/970`, TOP/BASE by `gain/1000`, RMS by nothing. Only a gain word of 1010 makes peaks exact, 970 makes AVG exact, 1000 makes TOP/BASE exact; no single gain word makes the four statistics agree (max spread 1010/970 = 4.1 %). At the accepted extremes (900, 1100) peaks read 0.891× / 1.089×.
2. **Truncation of `lr = vdiv/25`.** Zero for every table V/div (all multiples of 25). For an arbitrary V/div the loss is < 25 µV per code (e.g. 0.0014 % at 1.23 V/div): negligible next to item 1.
3. **Dead-bands.** MAX/MIN/PP are forced to 0 inside ±vdiv/4 = ±6.25 codes (±0.25 div) of ground, AVG/RMS inside ±vdiv/50 = ±0.5 code, at every V/div (the band scales with V/div, so it is a fixed fraction of the screen). A signal smaller than ±0.25 div about ground reads exactly 0 peak. (Rows with `0.0000` in the first table at +40 codes are the signal exactly at ground, i.e. the reference value is 0, not a stock error.)
4. **TOP/BASE bins.** Lower edge of a 2-code bin: 0–1 code (≤ 0.67 % of a 6-division span); visible in the table as TOP/MAX ≈ 0.975 vs 0.990 at gain 1000.
5. **Position.** The stock engine subtracts `pos` before applying the gain, so gain also scales the position term; at position ±40 codes the peak reading shifts by exactly `lr·40` before gain. One position step is exactly one code (4 % of a division).
6. **Probe attenuation.** Display/snapshot value is ADC-input referred; ×10/×100 is applied once by the consumer. The new `#MEASX` answers `PROBE_X` and never pre-applies it (host-tested).
7. **Native shared arithmetic (`meas_nominal_pos`).** Resolution is 1/1024 code on the mean and 1/32 code on the square root, i.e. at most ≈0.031 code on RMS/AC RMS (12.5 mV at 10 V/div, 1.25 mV at 1 V/div) and ≈1/1024 code on the mean. This is a resolution limit, not a systematic error, and is below the stock gain-divisor effect.
8. **Offset/gain (DAC side).** Unchanged from FW-DEV-01 F5–F7 (4.965 DAC LSB per code, position-sign-dependent gain, wrap guard): software arithmetic only; its physical effect remains **I**.

## Raw program output
```
== 1/5. gain word x divisor x position (stock engine / double reference), vdiv 1V, square wave codes +40/-30 about the baseline ==
GAIN  POS(codes)  MAX     MIN     PP      AVG     RMS     TOP     BASE
 900   -40       0.8911  0.8911  0.8911  0.9278  1.0000  0.8888  0.9000
 900     0       0.8911  0.8911  0.8911  0.9278  1.0000  0.8775  0.9000
 900    40       0.0000  0.8911  0.8911  0.9278  1.0000  0.0000  0.9000
 970   -40       0.9604  0.9604  0.9604  1.0000  1.0000  0.9579  0.9700
 970     0       0.9604  0.9604  0.9604  1.0000  1.0000  0.9457  0.9700
 970    40       0.0000  0.9604  0.9604  1.0000  1.0000  0.0000  0.9700
1000   -40       0.9901  0.9901  0.9901  1.0309  1.0000  0.9875  1.0000
1000     0       0.9901  0.9901  0.9901  1.0309  1.0000  0.9750  1.0000
1000    40       0.0000  0.9901  0.9901  1.0309  1.0000  0.0000  1.0000
1010   -40       1.0000  1.0000  1.0000  1.0412  1.0000  0.9974  1.0100
1010     0       1.0000  1.0000  1.0000  1.0412  1.0000  0.9848  1.0100
1010    40       0.0000  1.0000  1.0000  1.0412  1.0000  0.0000  1.0100
1100   -40       1.0891  1.0891  1.0891  1.1340  1.0000  1.0862  1.1000
1100     0       1.0891  1.0891  1.0891  1.1340  1.0000  1.0725  1.1000
1100    40       0.0000  1.0891  1.0891  1.1340  1.0000  0.0000  1.1000

== 2. truncation of lr = vdiv/25: lost micro-volts per code and relative error (table vdivs are exact multiples of 25; arbitrary vdivs are bounded by 24/lr) ==
vdiv      500 lr      20 rem  0  worst relative step error 0
vdiv     1000 lr      40 rem  0  worst relative step error 0
vdiv     2000 lr      80 rem  0  worst relative step error 0
vdiv     5000 lr     200 rem  0  worst relative step error 0
vdiv    10000 lr     400 rem  0  worst relative step error 0
vdiv    20000 lr     800 rem  0  worst relative step error 0
vdiv    50000 lr    2000 rem  0  worst relative step error 0
vdiv   100000 lr    4000 rem  0  worst relative step error 0
vdiv   200000 lr    8000 rem  0  worst relative step error 0
vdiv   500000 lr   20000 rem  0  worst relative step error 0
vdiv  1000000 lr   40000 rem  0  worst relative step error 0
vdiv  2000000 lr   80000 rem  0  worst relative step error 0
vdiv  5000000 lr  200000 rem  0  worst relative step error 0
vdiv 10000000 lr  400000 rem  0  worst relative step error 0
  arbitrary vdiv example 1234567: lr 49382 (exact 49382.68) -> 0.0014% per full scale

== 3. dead-bands: stock forces MAX/MIN/PP to 0 within +/-vdiv/4 of ground and AVG/RMS within +/-vdiv/50 (see F2). Smallest signal that survives, in codes: ==
vdiv      500: MAX/MIN band +/-125 uV = +/-6.2 codes; AVG/RMS band +/-10 uV = +/-0.50 codes
vdiv     5000: MAX/MIN band +/-1250 uV = +/-6.2 codes; AVG/RMS band +/-100 uV = +/-0.50 codes
vdiv    50000: MAX/MIN band +/-12500 uV = +/-6.2 codes; AVG/RMS band +/-1000 uV = +/-0.50 codes
vdiv   500000: MAX/MIN band +/-125000 uV = +/-6.2 codes; AVG/RMS band +/-10000 uV = +/-0.50 codes
vdiv  5000000: MAX/MIN band +/-1250000 uV = +/-6.2 codes; AVG/RMS band +/-100000 uV = +/-0.50 codes

== 4. TOP/BASE 2-code bins: stock reports the lower edge of a 2-code bin -> 0..1 code error = 0..0.67 % of a 6-division (150 code) span ==

== 5. position quantisation: pos = vdiv*off/25 is an integer multiple of lr; 1 code = 1/25 div = 4% of a division. Position moves the readout by exactly pos (no gain on pos in the stock engine; gain is applied after subtraction so gain scales pos too). ==

== 6. probe attenuation: the stock engine and the snapshot are ADC-input referred; x10/x100 is applied once by the consumer (display formatter / snapshot PROBE_X). Applying it in both places would be a x10/x100 error: guarded by tests (PROBE_X not pre-applied). ==

== 7. native shared arithmetic (meas_nominal_pos: 1/1024-code mean, 1/32-code sqrt, mean^2 in 1/1024 code^2) vs double reference ==
vdiv     n     mean_err_uV(max over 200 random)  rms_err  acrms_err
   10000   300         1.3        13.0        13.0   (lr 400)
   10000  3000         1.3        13.0        12.9   (lr 400)
  100000   300         4.7       124.7       124.9   (lr 4000)
  100000  3000         4.7       125.0       124.0   (lr 4000)
 1000000   300        38.7      1247.2      1249.3   (lr 40000)
 1000000  3000        39.7      1249.7      1239.6   (lr 40000)
10000000   300       385.7     12472.3     12493.2   (lr 400000)
10000000  3000       390.3     12497.4     12396.1   (lr 400000)
```
