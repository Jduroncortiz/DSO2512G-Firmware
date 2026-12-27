# Timing contract, R1: findings and rule

## Inputs and what is established

| Input | Source | Established? |
|---|---|---|
| `s[0xD0]` (rate) | `app_dsp_chan` passes `g64s(img+0xD0)` as the rate. LCD shows `set.rate_d` as MHz | Its meaning as the nominal acquisition clock is **inferred (I)** from the LCD and the DSP rule. The 12.5 MHz LCD value is the displayed nominal rate |
| `rec.param` | `a->ses.rec.param` (`acq_session.h:16`, "acq_plan.param used for reg 0x16") | Read decimation parameter of the record, used as the decimation |
| Count `n` | `s->count` | Exact |
| `g14 = 25000·n/win` | `app_usb.c` (window-geometry inference, R15) | **Inferred** (window geometry); not a sample rate |
| `tb_ns` | Timebase setting in nanoseconds | Setting value, not a measurement |
| Observed: LCD 12.5 MHz, count 3000, `DT_PS = 800000`, nominal 1.25 MS/s | Antigravity emulator capture (reported, not reproduced here) | Ratio is consistent with `param = 10`, **but the run's `rec.param` was not reported**, so decimation is **not established** |

**Important:** the ratio 12.5 MHz / 1.25 MS/s = 10 agrees with decimation 10, but it does not prove it. The old WAV3 `DT_PS` (800000 = `tb_ns·1e6/g14`) came from window geometry, not from `param`. That is why the value cannot be trusted as a sample interval.

## Rule (implemented, one function)

`dsp_timing_make()` (`dsp.c`) decides validity for both the DSP and WAV3:

| Condition | Status | `period_ps` | WAV3 output |
|---|---|---|---|
| `param == 1`, raw, complete, contiguous, not roll/partial, `rate > 0` | `DT_OK_NOMINAL` | `1e12/rate` | `TIMING=NOMINAL,DT_PS=<period>` |
| `param > 1` (valid otherwise) | `DT_OK_UNSCALED` | 0 | `TIMING=UNSCALED,DT_PS=NA` |
| Roll, partial, basis not raw, `rate == 0` or `> 1e12`, `param == 0`, no data | error (`DT_ERR_*`) | 0 | `TIMING=NA,DT_PS=NA` |

Sample payload is **always** exported when the snapshot itself is valid (the timing fields are metadata). FFT frequency validity (`freq_valid`) still requires `DT_OK_NOMINAL`, `period_ps != 0` and `n >= N`: **not relaxed**.

The legacy window-geometry inference is kept as `DT_INF_PS=`, labelled as an inference, and is never used for validity.

## Answers to the R1 questions

1. **Is the capture 10:1 decimated?** Not established from the reported numbers. The ratio is consistent with it. The new WAV3 fields `DEC=` and `RATE_HZ=` will show the actual `param` for any capture. Antigravity must report `DEC=` from a `#WAV3` reply for the observed run.
2. **Why DSP refused and WAV3 reported nominal?** WAV3 used the window-geometry inference and never looked at `param`. It now uses the same rule as the DSP, so the two can no longer disagree.
3. **Is any effective rate validated?** No. `DT_OK_NOMINAL` means `1e12/rate` is the **nominal** interval for an undecimated record. The rate itself (`s[0xD0]`) is inferred, not measured.
4. **Is the math timing now honest?** `#MATH?` reports `UNSCALED` for `param > 1`. Math is pointwise, so amplitude-level results remain valid, but no absolute time is claimed.

## Limitations (explicit)

- The clock source for `s[0xD0]` is not measured; nominal only.
- Validation on hardware is not in scope (no physical hardware operation in R1).
- One emulator capture is not a general proof. The contract is a rule, not a fit to one run.
- Whether `param` maps to decimation exactly as "1 of every `param` samples" is from earlier source reading (`acq_plan.c`, `ceil(x/3000)`) and has **not** been re-verified in this revision.

## Evidence still needed from Antigravity

For one capture at the LCD 12.5 MHz setting, report the `#WAV3` reply fields `DEC=`, `RATE_HZ=`, `TIMING=`, `DT_PS=`, `DT_INF_PS=`, and the count. This settles whether the reported decimation was 10.
