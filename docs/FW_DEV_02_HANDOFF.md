# FW-DEV-02 technical handoff — stopped navigation, native cursors, native measurements

Branch `feature/fw-dev-02-navigation-and-measurements` (from FW-DEV-01 `f9fa537`). Nothing is merged or published; R25-R1 stays the frozen physical-evaluation baseline. **No physical qualification is claimed**; everything is host/Unicorn-verified only.

## 1. Stock key-handler equivalence (handler `0x8001425C`, Unicorn, 1500 random settings images)
Script `v10_firmware/tests/emu_diff_r25_hpos.py` (writes private vectors outside the repo). Only `s[0x20]` (RUN, zoom off), `s[0x28]` (STOP, zoom off) and `s[0x148]` (zoom on) change; the popup fires only on clamping; gated when `s[0x10D]`, `s[0xF9]` or `s[0x10C]` ≠ 0.
* **Zoom pan — 793 cases, 0 mismatches.** step = `floor(((tz·1000) mod 2^32)/10)` (`/25` when `s[0x140]==1`), tz = low 32 bits of timebase entry `s[0x144]`; key 6 `+=`, key 8 `−=`; limit `((mirror−tz) mod 2^32)·6000`, `mirror = [0x8009E320]`; clamp sets ±limit and raises the popup. RUN and STOP identical (also with `s[0xED]≠0`).
* **Horizontal position — 333 cases (251 RUN, 82 STOP), 0 mismatches.** step `s[0x18]·1000/10` (`/25` fine); RUN key 8 `s[0x20] +=`, key 6 `−=`; STOP inverted on `s[0x28]`; limit `((s[8]−100)/2)·(1e12/s[0xD0])` ps.
* **Corrections to FW-DEV-01:** pan step was 10× too large (now `tbz·100` ps, `·40` fine); the ±6-division position clamp was wrong (now the stock limit above); zoom pan is allowed in STOP. Physical key↔logical-code mapping is **not** assumed; native `dir=+1` ≡ logical key 6.

## 2. Stopped navigation
Stock evidence: the main loop calls worker `0x8001747C` at timer cadence in RUN and STOP and re-reads the FPGA ring from `s[0x44]−s[0x30]` (`0x8000F7DC`); the read primitive writes regs 2, 3, 0x0B, 0x0C and CMD 0x10 only, never START/ARM. So stopped navigation = **ring re-read with a new window, never an acquisition**.
Implemented (`nav_stop`, `CTL_H_POS`, `CTL_ZPAN` in `app.c`): writes `s[0x28]` (or `s[0x148]`), re-derives, re-reads the max/min ring (`wf_src==1`), rebuilds the display (and second view). It copies only the window fields into the session config (never `acq_session_set_cfg`), keeps `set_epoch`, `ses.rec.seq`, `frames` and the sample buffers, and restores everything if any step fails. `nav_gen` counts navigations (`#CUR?` `NAV=`).
**Observed existing behaviour:** `RUNSTOP` commits settings and clears `rec.valid`/`st.valid` (so `#MEASX` after STOP reports `UNAVAILABLE` until a capture is retained again); what stays is the display record, ring and buffers. Gating therefore uses `wf_valid`, `wf_epoch==set_epoch`, `wf_src==1`, not `rec.valid`.
**Not established, refused (documented blockers):** resampled path (`s[0xEF]≠0`: the fast fetch borrows the session and its fetch order for a *stopped* second view is unproven), normal-sample source (`s[0xF4]==1`), roll, Limit. A stopped zoom pan whose second view needs the resampled domain restores `rec` exactly after building (found by test).

## 3. Native cursors (`cursor.c`, independent design)
2 voltage + 2 time cursors, individual selection/positioning (step 5, fine 1), visibility off/V/T/V+T, channel A/B, menu items `CUR SHOW/SEL/MOVE/CH`, drawn on the main panel with a `CUR A|B NOMINAL` readout; read-only USB `#CUR?`. V = `(vdiv/25)(code−128) − pos`, tip = V·probe (applied once); t = (col−150)·tb·40 ps (screen-centre referenced); 1/Δt only for Δt≠0; unavailable ≠ zero (`NA`). Moving a cursor performs zero FPGA writes (tested).

## 4. Measurement architecture and enhanced measurements
`meas_if.h`: category A stock-compatible (`#MEAS`, unchanged), B native (`meas_native.c`, `#MEASX`), C presentation (`meas_fmt.c`). `struct meas_src` carries capture id, epoch, channel, representation, basis (raw/resampled/display), calibration status, partial/roll, count, timing, V/div, position. **Audit result:** min/max/pk-pk/mean/RMS/AC RMS already existed for CH-A only (`meas_nominal_pos`, exact 64-bit); new: interface, CH-B, validity/identity, clipping counters, DC (= mean, by definition of the stored window), refusal of resampled/partial data, `#MEASX`. n ≤ 65535, 64-bit accumulators, probe not applied twice, AC RMS invalid for n=1 (not zero), time quantities none (no timing metadata). Resolution of the shared arithmetic: see `FW_DEV_02_CAL01_QUANTIFICATION.md` §7.

## 5. CAL-01 continuation
`FW_DEV_02_CAL01_QUANTIFICATION.md` + `tools/cal_quantify.c`. Software effects are quantified; **they do not explain fpv191's whole nonlinear error** and no correction table exists.

## 6. EMU-02 supplement
`FW_DEV_02_EMU02_RESPONSE.md`: four confirmed native layout overlaps corrected; the acquisition-readiness predicate (reg 0x0F bit 0 after START/FORCE, bit 1 after LATCH; reg 0x12 is signal-presence only). `FW_EMULATOR_HARDWARE_INTERFACE.md` §13 and a standalone copy were updated.

## 7. Resource impact (vs FW-DEV-01; Standard / DIAG)
| | FW-DEV-01 | FW-DEV-02 |
|---|---|---|
| Standard `v10_app.bin` | 96,968 B | 104,536 B (+7,568) |
| DIAG `v10_app.bin` | 97,244 B | 104,824 B (+7,580) |
| bss Standard / DIAG | 66,540 / 66,556 | 66,556 / 66,572 (+16: cursor state, nav counters) |
| static stack bound (main) | 3,056 B | 3,664 B of 4,096 (+608; `app_ctl_adjust` frame 936 B because of the 345-byte snapshot in `nav_stop`) |
Standard SHA-256 `b08f48c716fe59732ef829754f61882998900c44f297ccd051cd5330c15b0b8e`; DIAG `25640a35e9374d99427170bb1fcaf9f6d17da76932306bfd762e3ceb0bef2b08`. Built binaries (stock-body builds) stay local. No change to the acquisition loop (no per-sample work added); cursor drawing is display-only; measurements run on demand over ≤ 3000 samples in integer arithmetic; the only 64-bit division is 1/Δt. Margin of 432 B stack is thin: FW-DEV-03 should shrink `nav_stop`'s snapshot (static buffer) before adding more.

## 8. Tests
Executed: `hosttest-r25-nav` (568 checks, 0 failures: cursor math vs double reference, measurement math vs double reference incl. clipping/partial/resampled/n=1/n=65535, stopped-navigation preservation, no START/ARM, zero FPGA writes for cursors, `#CUR?`/`#MEASX`, layout overlaps), `hosttest-r23-app` 137/0, `hosttest-r13app` 81/0, r16 7078/0 and 16/0, r22-app 30/0, r21-app 63/0, r14meas 17451/0, r23-interp 5695/0, r23-pwrkey 4000/0, r24-norm 5085/0, r24-freq 3425/0, verification Tiers 1–3 (see report footer). Skipped (local vectors/stock not regenerated this session): the vector-dependent differential tests (r9…r22-auto) — **not counted as passes**. The Unicorn equivalence runs (1500 images) are analysis; no committed host test replays them because the vectors are private.

## 9. Recommended FW-DEV-03
1. Replace the `nav_stop` stack snapshot with a static/shared buffer; re-measure stack.
2. Establish (with Unicorn) stopped navigation on the resampled and normal-sample sources, then lift those gates.
3. Cursors: tie time cursors to the trigger position once the window geometry (`g14`) is verified; cursor-pair presets (e.g. "track max/min").
4. Measurements: period/frequency/rise-time on the native interface once timing metadata is validated; optional float-free FFT preparation (radix-2 over ≤ 1024 samples, fixed-point, <2 KiB RAM).
5. Re-check EMU results when Antigravity supplies the readiness model (reg 0x0F bit 0/1).
