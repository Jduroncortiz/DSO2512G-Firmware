# FW-DEV-03-R1 protocol changes (for the PC application)

Protocol `PROTO=2`. All changes are **additive or clarifying**; no waveform payload byte changed. Baseline: `9519bd34`.

## Summary of changes

| Command | Change | Compatibility | Action for the PC application |
|---|---|---|---|
| `#CUR?` | `NAVAIL=` now emitted **once** (was twice, DEFECT-04) | Compatible: a parser that took the first occurrence sees the same value | None; a parser that rejected duplicates now succeeds |
| `#MATH?` | `TIMING=` is now status-driven: `NOMINAL` (both inputs `DT_OK_NOMINAL`), `UNSCALED` (inputs decimated, `param > 1`), `NA` (math not valid). Was hard-coded `NOMINAL` | **Behaviour change** for decimated captures | Treat `UNSCALED` as "pointwise valid, no absolute time" |
| `#MATH?` | `UNIT=` tokens unchanged (`UV`, `UV`, `UV`, `MV2`, `MILLIRATIO`), now generated from one source (`dsp_op_unit`) | Compatible | Interpret: ADD/SUB in µV, MUL in mV², DIV as milli-ratio (value/1000 = ratio) |
| `#FFT?` | **New** `BIN_MILLIHZ=`, `PEAK_MILLIHZ=` (milli-Hz) | Additive | Use these names |
| `#FFT?` | `BIN_MHZ=`, `PEAK_MHZ=` **unchanged values** (milli-Hz), now documented as **legacy and misnamed** | Compatible numerically; the name is wrong | Migrate to `*_MILLIHZ`; do not divide or multiply by 1e6 as MHz |
| `WAV3` | `DT_PS=` is emitted **only** for `param == 1`, a valid rate and `DT_OK_NOMINAL` (value `1e12/rate`). Otherwise `DT_PS=NA` | **Behaviour change**: previously always a number when timing was nominal | Treat `DT_PS=NA` as "no absolute sample interval" |
| `WAV3` | `TIMING=` now `NOMINAL` / `UNSCALED` / `NA` from the same rule as the DSP | **Behaviour change** | Same as above |
| `WAV3` | **New** `DEC=` (read decimation, `param`), `RATE_HZ=` (`s[0xD0]` at capture time) | Additive | Use to see the actual decimation |
| `WAV3` | **New** `DT_INF_PS=` (legacy window-geometry inference, `tb_ns·1e6/g14`), or `NA` | Additive | Display only as an **inferred** value, never as a validated interval |
| `WAV3` sample payload | **Unchanged** (same bytes, same `CNT`, `LEN`, `MASK`, `ENC`) | Compatible | None |

## Unit contract

| Field | Quantity | Unit | Reference |
|---|---|---|---|
| `#MEASX` `PP`, `MEAN`, … | voltage | µV | ADC-referred (`REF=ADC`, `PROBE_X` given separately) |
| `#MATH?` values (`MIN`, `MAX`, `ADD`, …) | voltage | µV (ADD/SUB), mV² (MUL), milli-ratio (DIV) | **Probe-tip** referred (`REF=TIP`, probe multiplier applied in `app_dsp_chan`) |
| `#FFT?` `PEAK_AMP_Q8` | amplitude | Q8 code (256 = 1 ADC code), one-sided | ADC code scale |
| `#FFT?` `PEAK_AMP_UV` | amplitude | µV | ADC-referred |
| `#FFT?` `PERIOD_PS` | sample interval | ps | only when `FREQ=NOMINAL` |
| `#FFT?` `BIN_MILLIHZ`, `PEAK_MILLIHZ` | frequency | milli-Hz (Hz × 1000) | only when `FREQ=NOMINAL` |

**Calibration:** no value is physically calibrated. `CAL=NONE` (FFT), `CAL=STOCKDEFAULT` / `REC-UNVERIFIED` (WAV3), and the `SCALE=NOMINAL` tag mean the scale is nominal. `DT_PS` / `PERIOD_PS` are **nominal** (`1e12/rate`), and `rate` is taken from `s[0xD0]` (inferred), not measured.

## Migration

1. Read `DT_PS` only if it is numeric **and** `TIMING=NOMINAL`. Otherwise show "no absolute interval".
2. Read `BIN_MILLIHZ` / `PEAK_MILLIHZ` when present. If only the legacy names are present (older firmware), the values are still milli-Hz.
3. A parser that required one `NAVAIL` may now rely on exactly one.
4. Never convert the legacy `*_MHZ` names as megahertz.

## Command reference for the timing fields

| Field | Source | Notes |
|---|---|---|
| `DEC=` | `snap->rec_param` (`a->ses.rec.param`) | 1 = undecimated |
| `RATE_HZ=` | `snap->rate_hz` (`s[0xD0]`) | 0 = unknown |
| `TIMING=` | `dsp_timing_make()` (single rule) | Same result the FFT frequency gate uses |
