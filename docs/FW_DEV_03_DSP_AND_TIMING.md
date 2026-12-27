# FW-DEV-03 — timing contract, retained-capture model, math channels, FFT (reference)

Evidence classes: **H** host-verified against independent references · **A** ARM-compiled code executed in the Unicorn ARM model (instruction counts, bit-identical results vs host) · **S** static analysis · **U** unknown / physically unverified. **Nothing here is physically qualified; amplitudes are NOMINAL (stock default scale, calibration not validated) and time is NOMINAL.**

## 1. Capture ownership and validity (what STOP does)
Findings (code: `ctl_commit`, `acq_session_set_cfg`, `acq_session_samples`, `nav_stop`):
* `rec.valid` is a CPU-side statement "the session buffers `ses.buf[0..1]` hold the raw samples of capture `rec.seq`". `acq_session_set_cfg()` clears it unconditionally because the *next* capture might read something different. `RUNSTOP` goes through `ctl_commit`, therefore STOP cleared it although **no byte of the buffers, the FPGA ring or the display record had changed**. That clearing was a conservative side effect, not a data-validity decision.
* Distinct states (all separate in the code, now documented):

| State | Owner / location | Valid while |
|---|---|---|
| Last completed acquisition (identity) | `ses.rec.seq` | increments on every completed capture |
| Retained **raw** samples | `ses.buf[0/1]` (3000 B each), flag `ses.rec.valid` | until the next capture starts, a fast (resampled) capture borrows the session, a fault, or a configuration change that alters what the buffers mean |
| Retained **resampled** samples | `fw.outa/outb` (300 columns), `fi_valid`, `fi_epoch` | never exported or measured as raw (`rec.interp`, `fi_valid`) |
| Display envelope / rows | `wfa/wfb`, `wf_valid`, `wf_epoch` | until settings epoch changes; rebuilt by stopped navigation without touching the capture |
| FPGA-resident capture | the FPGA ring | not owned by the CPU; re-read by stopped navigation (no START/ARM) |
| Capture metadata | `ses.rec` (seq, count, param, partial, roll, interp, trig_pos) + `ses.cfg` | travels with `rec`; never rewritten by display-only operations |
| Current acquisition configuration | `img`, `set`, `ses.cfg` | live |
| Display-only settings | cursors, math/FFT controls, zoom view, `nav_gen` | not part of the capture |

* **Implemented rule** (`ctl_commit`): when a commit does **not** bump the settings epoch (RUN/STOP, SINGLE, channel select, pan) and every configuration field that determines the buffer contents is unchanged (channel layout, multiplier, read window, roll flags, scale) and the display record belongs to the current epoch, `rec` is restored after `set_cfg`. Counter `ret_kept`. Any later capture, fast path, fault, or epoch bump clears `rec.valid` through the existing code (unchanged).
* Not relabelled: `rec.seq` is untouched, measurements/spectra report `CAP`/`RESULT_ID` so a consumer can tell a retained capture from a new one. A stale result is reported `CURRENT=0` / `RESULT=NA`, never as current.
* Result: after STOP `#MEASX`, cursors, math and FFT remain available for the retained raw capture (H: `hosttest-r25-nav` D2/D3).

## 2. Stopped navigation availability (explicit)
`app_nav_state()` / `#CUR?` `NAVAIL=` : `YES` (STOP on the max/min ring path, implemented FW-DEV-02), `LIVE` (RUN), `NODATA`, `STALE`, `RESAMPLED` (`s[0xEF]==1`), `NORMALSAMPLE` (`s[0xF4]==1`), `ROLL`, `LIMIT`. Only `YES` is implemented. The others stay **refused** because: resampled display needs the fast-fetch geometry for the new window (borrows the session); the normal-sample re-fetch depends on `s[0x38]`, whose derivation under a STOP position change is **not Unicorn-verified** (the FW-DEV-02 differential covers the key handler only); roll windows fill at the acquisition cadence. No display data is ever synthesised and no acquisition is started to redraw. Zoom pan in the ring path was delivered in FW-DEV-02 and keeps its retained-capture restoration.

## 3. Timing and alignment contract (`dsp.h`, `struct dsp_timing`)
Relationships (nominal unless marked): FPGA rate `R = s[0xD0]` (Hz, I); read decimation `param = rec.param` (reg 0x16 ← param−1, meaning U); samples per capture `rec.count = x/param` ≤ 3000 (D, `acq_plan.c`); sample interval `T = 1e12/R` ps **only if `param == 1`**; display columns = 300 with `s[0xE4]` samples/column (float, display spacing only — never a time base); trigger position `s[0x30]` samples before the trigger (I). Resampled (`s[0xEF]==1`) and max/min envelope data are display products with no uniform contiguous record.

| Status | Meaning | FFT bins | Frequency axis | Pointwise math |
|---|---|---|---|---|
| `DT_OK_NOMINAL` (0) | raw, complete, non-roll, `param==1`, rate known | yes | **nominal** (`period_ps = 1e12/R`) | yes |
| `DT_OK_UNSCALED` (1) | raw, complete, uniform, `param>1`: decimation time meaning not established | yes (bin index) | **refused** | yes (equal param/capture/length required) |
| `DT_ERR_BASIS` / `PARTIAL` / `ROLL` / `RATE` / `NODATA` / `LEN` | resampled/display, partial roll window, roll, no rate… | refused | refused | refused |

`calibrated` is never set (no measured rate reference exists). FFT bins are never derived from pixel spacing or the configured timebase alone. Math pairs additionally need: both channels present, identical `capture_id`, identical `n`, identical timing status/period/param, valid vdiv.

## 4. Math channels (`dsp_math_value`, `app_dsp.c`)
Operations `A+B, A−B, B−A, A×B, A÷B`. Voltage (tip-referred): `v = (code−128)·(vdiv·probe/25) − pos·probe` in µV (same definition as `meas_nominal_pos`, probe ×1/10/100 applied per channel). Units: `UV` for sum/difference, `MV2` (µV·µV/10⁶ = mV²) for the product, `MILLIRATIO` (×1000) for the quotient. Flags: `CLIP` (code 0/255 in either input), `DIV0` (denominator exactly 0 → no value, trace gap), `DIVNEAR` (|denominator| < one code step), `RANGE` (clamped quotient or operands beyond ±3·10⁹ µV; keeps products < 9.2·10¹⁸). Controls (native menu only, no USB control): `MATH` on/off (needs A+B), `M OP`, `M SCALE` (1-2-5 table, defaults 1 V/div, 1 V²/div, ratio 1/div), `M POS` (±10 half-divisions). Trace: one sample per column from the **raw** record at 20 px/div around the panel centre (own scale; the channel rows use the stock row mapping), magenta, label `M <op> <scale>/DIV [CLIP] [DIV0] [RNG]` at y = PY+PH−32. Summary (min/max/clip/div0/near/range over **all** samples) per capture identity. Nothing in `img`, `set` or the session is written (H: image compared byte-for-byte).

## 5. FFT (`dsp_fft_run`)
Fixed-point radix-2 DIT, Q15 twiddles from one 257-entry quarter-sine table (514 B), 1/2 scaling per stage (output = DFT/N, no overflow), int16 workspace 2×2 KiB static, sizes 256/512/1024 (`dsp_fft_fit`: largest ≤ record length, 0 if < 256). Input: first N samples of the **raw** record of CH-A or CH-B (never an envelope). Windows: rectangular, Hann (periodic, coherent gain ½). DC: `KEEP` (bin 0 reported, never the dominant marker) or `REMOVE` (mean subtracted before windowing). `mag[k]` = |X[k]| in 1/256 code, scaled 1/N, window **not** gain-corrected; `peak_amp_q8 = 2·|X|/CG` (one-sided amplitude: ×2 rect, ×4 Hann), bin-centred peaks (scalloping loss not corrected: up to ≈3.9 dB rectangular / ≈1.4 dB Hann for a tone half-way between bins); `peak_frac16` parabolic offset (1/16 bin); `clip_lo/hi` counted in the transform record; frequency fields only if status `DT_OK_NOMINAL` (`freq_valid`, `period_ps`, `bin_hz_x1000` in mHz, `peak_f_mhz`). Amplitude to volts: `dsp_q8_to_uv` with the nominal vdiv — displayed `~` (nominal). Update policy (`app_dsp_update`): once per new capture identity or parameter change, at most every `DSP_MIN_FRAMES = 8` frames while captures stream, **never** for STOP re-draws; spectrum view is a pure redraw of the cached result.
View: dedicated spectrum view (replaces the trace panel: no cost for a combined view, no overlap with traces/cursors/math) — 300 columns max-held over 128/256/512 bins, 0 dBFS top (full scale = 128 codes), 20 dB grid (90 dB range), red dominant marker, grey DC bin, readout `PK <freq NOM | BIN k (NO FREQ)> <amp>~ [OLD] [CLIP]`, axis labels 0 / fs/4 / fs/2 or `BIN`.

## 6. Numerical reference results (H unless marked)
`tests/test_dsp_host.c` (`make hosttest-dsp`, ASan/UBSan, 572 checks, 0 failures) against double DFT / exact integer references:
* DC (rect: bin 0 = mean·CG within ±3/256 code; Hann gain ½), DC removal (bin 0 ≤ 2), bin-centred sine (peak bin exact, amplitude within 1 code, fractional ≤ 1/16), non-bin-centred 16.37-cycle sine (estimated 16.37 within 0.25 bin rect / 0.15 Hann), 3-component signal (dominant exact), zero and near-zero signals (all bins 0 for zero), clipped square-ish input (counters > 0), all for N = 256/512/1024 × rect/Hann.
* **Worst |magnitude error| over all cases: 4.09 units of 1/256 code** (= 0.016 code = 1.6 % of ONE ADC step; DC-heavy staircase through the application path: 6.0). Test thresholds ≤ 5 (8 clipped, 12 application).
* Frequency: 250 MS/s, N = 1024, 64 cycles → bin 244140.625 Hz (`BIN_MHZ=244140625`), peak within the 300 kHz test tolerance (~1 bin) of 15.625 MHz; invalid timing (display/resampled/partial/roll/no rate) → no frequency; decimated → bin index only.
* `dsp_db_q4` max error 0.072 dB over 1…70000.
* Math: exact equality with an independent evaluation for ADD/SUB/MUL (±1 for DIV rounding) at 79 sample positions, divide-by-zero flagged, near-zero flagged, clipping flagged, ±2·10⁹ µV scales without signed overflow, every incompatibility refused (id, length, timing, basis, absent channel, vdiv, op, index).
* **A (ARM execution in Unicorn)**: the ARM-compiled `dsp.c` (`tools/dsp_arm_bench`) gives bit-identical checksums to the host build for FFT 256/512/1024 × rect/Hann and all five math operations (11/11).
* Integration: application FFT of the real native acquisition path equals an independent DFT of the retained buffer (≤ 6 units); STOP keeps results (no recompute); parameter change recomputes once; partial/resampled records refused.

## 7. Cost (A, Unicorn instruction counts; NOT cycles, NOT hardware time)
| Operation | Instructions |
|---|---|
| FFT 256 rect / Hann | 146,755 / 151,152 |
| FFT 512 rect / Hann | 311,624 / 317,824 |
| FFT 1024 rect / Hann | 657,764 / 668,358 |
| Math summary, 3000 samples: ADD / SUB / MUL / DIV | 519,014 / 522,014 / 1,319,568 / 1,246,738 (soft 64-bit divide; ~174 / ~440 / ~416 per sample incl. compatibility check) |
Display: spectrum draw = 300 vlines + ~12 texts (no transform); math trace = ≤ 300 evaluations + vlines per draw. FFT/math never run inside the acquisition loop's FPGA transfers; `app_dsp_update` runs after `step_trig`/capture, bounded by the update policy. Acquisition-loop impact on real timing is **U** (needs hardware/EMU-03 cycle evidence).
