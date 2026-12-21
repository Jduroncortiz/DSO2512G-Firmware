# V10-R23 — Native zoom, fast-timebase interpolation and acquisition settling (branch `v10-r23`, private, experimental, NOT physically validated)

Evidence tags: **S** read from stock disassembly, **R** reconstructed in C, **H** host/Unicorn-tested against the stock routine, **I** inference, **U** unknown. Nothing here has run on hardware. No flashing, no hardware access, no full-flash image, no push, no release. Unicorn runs execute stock routines with controlled numerical inputs (format vectors, NOT an instrument model); no simulated acquisition is offered as evidence of performance. Stock-derived table `fi_interp_tab_b` is generated locally only (`tools/extract_interp_tab.py`, git-ignored, never distributed).

## 1. Result
| Objective | State |
|---|---|
| Fast-timebase interpolation (`s[0xEF]==1`) | Implemented natively (`fast_interp.c`), Unicorn-equal to stock `0x800064E0` (300 cases) and driver `0x8001331C` (1200 cases, 3 refused fail-closed): 5692 checks, 0 failures. Integrated in the acquisition session, waveform, measurement and USB paths. Needs local table B (generated from the local stock body); without it the path fails closed. |
| Native zoom (key `0x8D`, handler `0x8002239C`, second view `0x80022278`) | Implemented: stock toggle semantics (`zoom_key`), transactional apply, native second view for `s[0xEF]==0 && s[0xF4]==0` (envelope source) and `s[0xEF]==1` (interpolation source). Other parameter combinations refuse explicitly (`APP_ERR_ZOOMSRC`). |
| Settling state machine `0x8001A1F0` | **Finding (S, H): it is not front-end settling.** `0x8001A1E4` is the PE11 key state machine polled by the 15 ms timer `0x80182904`. Reconstructed as `pwrkey.c` (pure module, 4000 Unicorn cases, 0 failures); its power-off sequence is reported only, never executed; not wired into the app. No stock front-end/relay settling state machine exists (searched all `0x8000A8DC/0x8000A908` delay callers and timer-set callers); native readiness stays the shared epoch / `fe_ready` gating + AUTO stage timers, no invented delays. |
| Channel / mask semantics | Documented in section 6; CH-B fetch/measurement gate (`s[0x78]`) and top/base gate (`mask & 0x1808`) implemented; one question remains open (section 6). |
| USB representation | Done (section 7). |

## 2. Call graph (S)
```
worker 0x8001747C -> 0x800176B4 (ef==1: count 300, divisor 25000, s[0xD0] timebase)
   -> driver 0x8001331C : u=1e6/ns, base=table[0x8002BBA4]+0x1F
        -> probe 0x8001058C (trigger search; STOP branch reads 0x801B20B8+0x36)
        -> fetch 0x80010720 (ef!=0 ring geometry) -> 0x8000F7DC
        -> resample 0x800064E0 (CH-A 0x801EA4D0->0x801EDB80, CH-B 0x801EC028->0x801EF6D8)
        -> align 0x80010964 ; frame counter [0x8009E34C] mod 10
   -> engines 0x80006AD4 / 0x800066C8 / 0x800061AC on the RESAMPLED buffers
column builder 0x80007DF8 (ef!=0 -> 0x8001331C, ef==0 -> 0x8001C42C [normal sample path, NOT reconstructed])
main loop 0x80015874 -> s[0x145]!=0 ? 0x80022278 : 0x800121F4
0x80022278: main view, then s[0x14]=s[0x144], s[0]=0, s[0x150]=1, 0x800070F8, second record set 0x801B2F2C/0x801B33E2 (0x80011B34 if ef==0&&F4==0, else 0x80007DF8), restore.
```

## 3. Interpolation algorithms (S, R, H)
* Mode: `acq_derive` gives ef=2 ("Limit") for R<15, ef=1 for R<300, else 0. Ladder for ef==1: ns ∈ {200000,125000,100000,50000,40000,25000,20000,12500}, u=1e6/ns ∈ {5,8,10,20,25,40,50,80}, count table = 3u.
* Geometry: S=s64[0x38]; pos/adj0 from ceil/trunc of S/1000; start=head−pos−u−0xF wrapped by `s[0x10]`; fetch `0x1F+2u` (+u more after probe) with param 1; CH-B only if `s[2]==1`.
* Probe: hysteresis lo=clamp(level−2,≥10), hi=min(level+2,0xF0); first qualifying edge (slope per `s[0x42]`) wins; default off4 = (ns·u)·0xD1B71759>>46. STOP branch not mapped → native refuses (`FI_ERR_STOP`).
* Alignment: off=off4+((adj0·ns)·0x6B5FCA6B>>32>>22); out[i]=out[i+off] for 300 columns; CH-B extra offset by `tb64`: 10→10, 20→4, 50→2, else 0.
* Resampler `0x800064E0`: polyphase, 25 phases × 31 taps, step=(float)(250000/ns), emit when counter == (u16)acc, `>>15` truncating, clip [0,0x7F8000], max 680 outputs. Table A (`0x8002C5C4`) is exactly 2-tap linear, `w1=round((2p+1)·32768/50)` (public, in source). Table B (`0x8002BFB6`, 775 int16, windowed sinc) is stock-derived and local-only. Selection: ns≤20000 && clk>200 MHz → A; `s[0]!=0` → B; else by `s[2]` and `s64[0xD0]` vs clk → A/B.
* `FI_ERR_SHORT`: where stock would read stale bytes (off+300 > nout) native fails closed.

## 4. Native fast-timebase path (R, H)
`fast_interp.c` → `acq_session_fast_begin/fast_fetch/fast_end` (fetch errors → FAULT, disarm) → `app.c fast_capture`; record flagged `rec.interp=1`, `rec.valid=0` (interpolated data never enters raw slots). Waveform columns come from `wf_cols_from_buffer` on the resampled buffers (`wf_src=3`); no fallback to plain decimation. Measurements run the stock engines on the resampled bytes with provenance `interp=1`. Epoch invalidation drops all of it when settings change.

## 5. Zoom (S, R, H)
* Key `0x8D` = long-press (0x80) of base key `0x0D`. The physical label is unidentified (U); plain `0x0D` stays native TIMEBASE+1.
* Toggle semantics unchanged from R20 (`zoom_key`): saves/zeroes `s[0x78]`/`s[0xB8]`, `s[0x144]=s[0x14]−3` (floor 0xC), silent decline if `s[0xF9]||s[0x10D]||s[0x10E]||s[0x13B]`, "Limit" popup outside `s[0xED]==0 && …tb 0xC..0x18`.
* Native wiring: `app_zoom_key` (RUN phase only, refused while AUTO is requested/active or `s[1]==4`), `ctl_commit` transaction with epoch bump, restore on failure. `build_zoom` builds the second record set from the zoom timebase via envelope (`acq_read_maxmin_cfg`, `zoom_src=1`) or `fi_run` (`zoom_src=3`). Measurements are suppressed while zoomed (stock zeroes the masks).
* Not native: UI draw consumers of `s[0x145]` (0x80014xxx, 0x8001f9xx), indicator `0x8002217C`, `[0x8009E314]` (treated 0), zoom parameters that need `0x8001C42C`.

## 6. Channel / mask analysis (S, I)
* `s[2]`: channel-B mode (physical CH-B participation: fetch, resample, display). `s[0x78]`/`s[0xB8]`: per-channel measurement-item enable masks (CH-A / CH-B). They do not enable/disable acquisition or the front end; disabling a measurement item does not stop capture (native: acquisition is unchanged, only the measurement engines are gated).
* Stock worker `0x800176B4`: engines `0x80006AD4`/`0x800066C8` run per channel; top/base engine `0x800061AC` only if `mask & 0x1808`. CH-B fetch/measurement is guarded by `s[0x78]` (not `s[0xB8]`) — native reproduces this exactly (`tb_off`, CH-B skip), test section H.
* **Open (U):** why the CH-B guard tests `s[0x78]`. Candidates: stock bug, or `s[0x78]` doubling as a "measurements active" flag. No evidence distinguishes them; native keeps the stock behaviour and flags it as a limitation. Next step: trace writers of `s[0x78]` in the menu code (0x8001Fxxx) to see if `s[0xB8]` is ever nonzero while `s[0x78]==0`.

## 7. USB (H)
`#WAV2,1` display (unchanged), `#WAV2,2` zoom second-view rows (`#ERR,UNAVAILABLE,NOZOOM` when not valid), `#WAV3` raw refuses with `#ERR,UNAVAILABLE,INTERPRAW` while interpolation is active (checked before the R21 ROLLRAW refusal; interpolated points are never exported as ADC data), `#MEAS` appends `,BASIS=RESAMPLED` and `TOP=NA,BASE=NA` when the item mask gates the top/base engine, `#STATUS` appends `INTERP=1`, `ZOOM=1,ZTB=n`. R22 read-only AUTO and denied remote AUTO are unchanged.

## 8. Verification
All host suites (hosttest, r5, r9, r10, r12, r13, r13wf, r13app, r14key, r14meas, r15key, r15meas, r16, r17, r18, r19, r19-life, r20-zoomauto, r21-roll, r21-app, r22-auto, r22-app, r23-interp, r23-app (55 checks), r23-pwrkey) and `arm_build make hosttest-g3`: 0 failures. `make all undef-app`: no undefined symbols. `make stack-check`: main bound 3056 B of 4096 B. `check_dist.py` OK (root and `v10_firmware/`). Frozen-hash check: 0 differences.

## 9. Artifacts (local, not distributed; NOT hardware validated)
| Artifact | Bytes | SHA-256 |
|---|---|---|
| `out/v10_app.bin` (native app) | 86,872 | `93d1d7a32743bdba0247d849c90f4d501b1aecc03939dadd3ea985bd7dbc31be` |
| `out/LOCAL_ONLY_candidate/app_candidate.bin` (NOT FOR INSTALLATION) | 86,904 | `2fcc0deed45a9266acc9c43b352d5bddb6952254eed13010f06cb06cf793d529` |
The R22 baseline was 79,096 B (`8d7238eb…de884`).

## 10. Blockers and next steps
1. Normal-sample source `0x8001C42C` → `0x80010720` non-fast branch: needed for zoom when the zoom timebase gives `s[0xF4]==1` and for `s[0xEF]==0 && s[0xF4]==1`. Next: reconstruct it as in R21 roll fetch geometry and Unicorn-diff.
2. Probe STOP branch (second settings copy `0x801B20B8+0x36`): unmapped; native refuses STOP in fast mode.
3. ef==2 ("Limit") not handled.
4. `[0x8009E314]` meaning; zoom UI consumers of `s[0x145]`; indicator `0x8002217C`.
5. Table B only through local generation; otherwise fail closed. `FI_ERR_SHORT` is a deliberate deviation from stock stale reads.
6. Item-mask → engine gating beyond the `0x1808` test is inference; `s[0x78]` question above.
7. Electrical front-end settling after relay switching: **corrected in R24** — no dedicated settling state machine was *identified* in the stock disassembly (0x8001A1E4 is the PE11 key machine), which does NOT show that the hardware needs no settling. See `docs/V10_R24_REPORT.md` section 9.
8. `pwrkey.c` intentionally unwired; power-off remains disabled.

## 11. Secondary items for R24 (not started)
Key 9 mapping; probe-scaled voltage readouts; FPGA regs `0x18/0x19` frequency feature (`0x8000F3F0`, caller `0x80010198`, gated by reg 0x0F bit 3, read-only).
