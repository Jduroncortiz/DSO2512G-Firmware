# V10-R15 report: core controls and stock measurement engines

Baseline `v10-r14` @ `9796eaa`; branch `v10-r15` (checkpoints `6fd1263`, `3c85905`, `dbce5eb` + documentation commit). Never pushed. `main` @ `6461034d9afceafb8fc42f59b1dc17935229bb5f`, tag `v10-developer-preview-r8.1`, `v10-r13`, `v10-r14` unchanged. No hardware was accessed. Evidence tags: S stock, R reconstructed, H host/Unicorn-tested, I inference.

## 1. Implemented
| Item | Class | Evidence |
|---|---|---|
| Main key handler `0x80013520` (RUN/STOP, SINGLE, channel select, CH-B toggle) | R, H | Unicorn: 500 vectors, 1014 checks, 0 failures |
| Trigger source / sweep / slope / level mode controls (s[0x40..0x43]) | R (fields S), native toggles | app test; labels from `0x8001C48C`, `0x8001C5xx` |
| Range, timebase, vertical position with stock limits | R (transcribed) | app test (81 checks) |
| Horizontal position | INDEPENDENT (no stock key exists) | app test |
| Engine `0x80006AD4` (pp, max, min, avg, rms) | R, H | Unicorn: 900 vectors incl. n = 0..3000, 0 failures; sqrt checked on 200,000 values |
| Engine `0x800061AC` (TOP / BASE) | R, H | Unicorn: 605 vectors, 0 failures |
| Engine `0x800066C8` (T+, T-, period, frequency, duty) | R, H | Unicorn: 595 vectors, 0 failures |
| UI: 16-item native menu, status line, stock measurement line (`STK PP/AVG/RMS/TOP/BAS`, `F .. HZ~ D ..%`) | native | ARM build |

Total differential checks in `hosttest-r15meas`: 215,003, 0 failures.

## 2. Corrections to earlier claims
* R13 said `0x80006AD8` is unreferenced: wrong. Entry `0x80006AD4`; callers `0x80017710`, `0x800177F8`, `0x80017908`, `0x80017A18`.
* R14 said calibration only affects the DAC bias: incomplete. The stock engine multiplies positions/levels by the per-mille gain (s[0x7C] A, s[0xBC] B) and divides by fixed 1010 (max/min) / 970 (avg) / 1000 (top/base).
* R11 `trig_en` is the slope bit s[0x42] (0 Rise, 1 Fall).
* The engine loops and divides by the caller count n (caller frame `[sp+0x508]`), not a constant 300 (fixed during R15; the first R15 port assumed 300).

## 3. Engine facts (S/R)
* `0x80006AD4`: r0 buffer, r1 out struct (`0x801F1230` A, `0x801F1298` B), r2 channel (0 A), r3 = rec[4..7] (stat max, stat min). Step lr = vdiv/25; per sample v = b-128; avg = ((lr*sum)/n - pos)*gain/970; rms from sum of squares via fdlibm sqrt with range scaling (x, x/1e4*100, x/1e6*1000, x/1e8*10000). Clip (stat_min<6 or stat_max>250) gives marker value 1; small signals zeroed.
* `0x800061AC`: top/base = most frequent level pair (level, level+1) in the upper / lower quarter of the raw range, threshold n*0xCCCD>>20 (about 5 %). Outputs out+8 (top-base), +0x10, +0x18.
* `0x800066C8`: hysteresis at mid +- span/8 (span/4 when s[1]==4), run lengths (max 100) between level changes, pair count, T+/T- in ps, period in ps, frequency = 1e18/period (micro-Hz), duty in permille (+0x60/+0x62), pair count to global `0x8009E350+2/+4`. Needs stat span >= 0x19.

## 4. Sample timing
Stock fetch `0x8000F7DC` programs FPGA reg 0x16 = decimation-1 and reg 3 = start; the buffer is a decimated fetch. G14 = 25000*n/(window) is "samples per division x 1000" (25000 for the 300-column case). Stock time per sample = tb*1000/G14 ns. So stock frequency derives from fetch geometry, not column index. In the native app the window span is taken from the session configuration; whether it equals the stock `r2-r1` is INFERENCE, hence the `~` (nominal) mark. Whether the FPGA decimation is plain or min/max is unresolved. Timing is NOMINAL, not verified.

## 5. Calibration, front end, roll, rollback
* Calibration: raw / nominal / validated stay separate; persistent calibration is never modified; gain defaults are used when no verified record exists.
* Front end: bit 17 (`0x80012678`), bits 14/15/23 (no writer), bits 13/22 (s[1] in 6..9) remain unresolved; no speculative writes added; s[1] 6..9 stays refused.
* Roll: ring fetch `0x8001331C`/`0x8001C42C` not traced in R15; explicit `WF_ERR_ROLLSRC` kept.
* Rollback: `ctl_commit` restores RAM only. Hardware is re-applied only after derive+validate succeed and through the `fe_ready`/`cfg_applied` gates, so a refused change never reaches hardware. A failure after partial hardware application is not rolled back; it ends in the existing fault state (`APP_FAULT`). Hardware rollback is not claimed.

## 6. Not done / open
Probe attenuation use, AUTO setup (`0x80008430`), zoom, key 9 meaning (s[0x130]), physical key names, roll fetch, FPGA decimation type, bits 14/15/23/17 behaviour, USB (dependencies only: controller init, interrupts, endpoints, descriptors, CDC, snapshot ownership; R8.1 untouched), per-channel B routing for position keys (I).

## 7. Build and verification
`make all undef-app`: "no undefined symbols", flags `-Os -Wall -Wextra -Werror`, soft-float, libgcc for double helpers.
* `v10_app.bin` 46,192 B, SHA-256 `f1f2647282af18ba8c38f055d2825cd49d254e8aa9d3d4166bd5d7eaacb4ed9c` (R14: 37,364 B, `8e3b09c8...`).
* `lcd_bringup.bin` `00fbd7c28235eca747ee7d5a31c5c06ab5aced7a5c5bf98755ab753790f58cdb` (unchanged).
* Passing: hosttest, -r5, -r9, -r10, -r12, -r13, -r13wf, -r13app (81), -r14key (400 vectors), -r14meas, -r15key, -r15meas, arm_build hosttest-g3.
* No simulated instrument or acquisition data was used; Unicorn executes the original stock routines only.

## 8. Physical validation required
Voltage scale and gain (nominal), sample spacing and G14, frequency/period, trigger behaviour, SINGLE, horizontal position, key behaviour, front-end bits. None of this is authorized or done.

Credits: skysurf, H1BAN, Tim Schuerewegen, fpv191 (evidence only; no third-party source copied).
