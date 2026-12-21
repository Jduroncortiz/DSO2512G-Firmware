# V10-R24 — Acquisition completeness, remaining instrument functions and system controls (branch `v10-r24`, private, experimental, NOT physically validated)

Evidence tags: **S** read from stock disassembly, **R** reconstructed in C, **H** host/Unicorn-tested against the stock routine, **I** inference, **U** unknown. Nothing here has run on hardware. No flashing, no hardware access, no full-flash image, no push, no new modified-stock revision. Host tests use control-flow-only fake transports and controlled numerical input patterns / format vectors; they are not instrument models and are not evidence of instrument performance.

## 1. Result
| Objective | State |
|---|---|
| 0A fast-timebase RUN/STOP | Done (R,H). Stock STOP branch of probe `0x8001058C`: centre `s[0x136]` (latched natively at RUN->STOP and SINGLE), initial side from `s[0x48]`. `FI_ERR_STOP` no longer returned. Lifecycle test: STOP stops new captures, retained buffers unchanged, failing transfer while stopped harmless, SINGLE completes through the STOP branch, RUN resumes. Unicorn: 300 resample + 1200 driver cases, 5695 checks, 0 failures. |
| 0B normal-sample source `0x8001C42C` | Done (S,R,H). `norm_src.c`, 1500 Unicorn cases, 5085 checks. Used for `s[0xEF]==0 && s[0xF4]==1` main view and zoom second view; no rescaling or clipping (count > 1536 refused). |
| 0C Limit `s[0xEF]==2` | Partially: meaning recovered (samples per screen R<15; popup "Limit"; display builder skipped). Native: explicit no-waveform state, `LIMIT=1`, banner. Deviation: stock keeps the previous record (U). Unreachable on the nominal timebase table. |
| 0D zoom completion | Two-panel MAIN/ZOOM view, "ZOOM TB a>b" header, explicit "no second view/waiting" messages, measurement N/A while zoomed (mask 0), exit restores via R23 path, `#WAV2,2` retained, zoomed/interpolated data never exported as raw ADC. Window indicator in the main view not implemented (see 10). |
| 1A frequency counter | Reader reconstructed (`freq_cnt.c`, 2500 cases) and polled read-only per capture when `s[0]==1`; `#FREQ?` returns counter, timeCnt, derived raw value, `UNIT=UNKNOWN`, `VALIDATED=0`. No unit, range or accuracy claim. |
| 1B/1C saved records | Format decoded (S); read-only parser + browser implemented (`saved_rec.c`, `#REC?`, `#REC,n`, `#REC,CLOSE`, on-screen "SAVED RECORD n/N ... NOT LIVE" viewer). Never writes, never resets the index, never merges stored settings into live state, never published as live. Format vectors only (15 checks + app section L). Local entry key not invented. |
| 1D probe presentation | USB voltages are ADC-input-referred; `#MEAS` carries `REF=ADC,PROBE_X=`; `#SET?` carries `A_PROBE_X/B_PROBE_X/VDIV_REF=ADC`; the reader applies the ratio exactly once. Display multiplies once. |
| 1E measurement selection | Masks `s[0x78]/s[0xB8]` are 7 (0 while zoomed) in every state reachable by a stock writer found; `7 & 0x1808 == 0` so top/base is never run in stock; native shows `TOP=NA,BASE=NA`. CH-B gate asymmetry (`s[0x78]`) kept; intent U. |
| 1F physical controls | See section 5. |
| 2A power key | PE11 machine `pwrkey.c` wired record-only (section 7). |
| 2B system menus | Section 8. |
| Settling documentation | Corrected, section 9. |

## 2. Verification
`make all undef-app`: no undefined symbols. `make stack-check`: main bound 3056 B of 4096 B, OK. Host suites (all 0 failures): hosttest, r5, r9 (929,951 checks), r10, r12, r13, r13wf, r13app (81), r14key, r14meas (7805), r15key, r15meas (215,003), r16 (7078 + glue 16), r17, r18, r19, r19-life, r20-zoomauto, r21-roll (+app 63), r22-auto (+app 30), r23-interp (5695), r23-app (94), r23-pwrkey (4000), r24-norm (5085), r24-freq (3425), r24-rec (15), `arm_build make hosttest-g3`. `check_dist.py` OK (repo root and `v10_firmware`). Frozen-hash check: 0 mismatches.

## 3. Artifacts (local, NOT hardware validated)
| Artifact | Bytes | SHA-256 |
|---|---|---|
| `out/v10_app.bin` (native app, public build) | 93,768 | `532024b27db59421a4d7a5ccba563d3b3d2b03edd22e6522b248cd43fc185ef9` |
| `out/LOCAL_ONLY_candidate/app_candidate.bin` (NOT FOR INSTALLATION, local-only) | 93,800 | `f956eb86c832da7525528e250ce3e1290a29c9c49cb323931b32bab890740597` |
R23 baseline: 86,872 B / 86,904 B.

## 4. Acquisition-mode integration matrix (R = reconstructed+host-tested, I = inference, U = unknown/untested, N/A = not applicable)
| Aspect | Normal | Roll | Fast-interp (`ef==1`) | Zoom | AUTO | Limit (`ef==2`) |
|---|---|---|---|---|---|---|
| Entry / exit | settings derive, transactional (R) | tb floor/derive, roll plan (R) | derive, level latch (R) | key `0x8D` toggle, transactional (R) | stage machine, local key only (R) | derive-only; refused tb 0..1; unreachable otherwise (R) |
| RUN/STOP | stop = no new capture, buffers retained (R) | roll stops, ring retained (R) | R24 STOP branch, retained buffers (R,H) | zoom toggle while stopped: no second view until next capture (U: FPGA read-out in STOP) | AUTO aborts to stop (R) | stopped like Normal |
| Trigger | R12 machine (R,H) | forced/free-run (R) | probe with `s[0x136]` (H) | inherits main | stage-driven | n/a |
| Capture validity / freshness | `wf_epoch==set_epoch`, failed capture never valid (R) | roll validity via ring plan (R) | `fi_valid` only after full success; `FI_ERR_SHORT` fails closed | zoom view valid only with matching capture epoch | AUTO results only after stage completion | no waveform published (`wf_valid=0`) |
| Retained waveform ownership | `wfa/wfb`, snapshot | roll buffers | `fi` buffers, raw A/B not overwritten | second view buffer separate | AUTO restores user settings | none |
| Rendering | single panel | single panel | `INT` source label | two panels MAIN/ZOOM | status text | banner "LIMIT: TIMEBASE BEYOND SAMPLING" |
| Measurement validity | engine results (R) | roll flagged | on resampled data; raw stats not computed | N/A (mask 0) | normal | none |
| USB | `#WAV2/#WAV3` raw ADC | roll flag | `INTERP=1`, never raw | `#WAV2,2` only | read-only status | `LIMIT=1` |
| Config change | epoch bump invalidates (R) | same | same | zoom exit restores | AUTO restores | same |
| Fault recovery | R20 bounded watchdog policy | same | same | same | same | same |
Concrete inconsistencies found and fixed in R24: (a) native used worker buffers for `ef==0 && F4==1`; now the stock normal-sample source; (b) fast-mode STOP was refused; now follows the stock probe; (c) top/base ran with mask bits stock never satisfies; now N/A; (d) a stored record cannot appear as live (separate state, `LIVE=0`). Open: stale-record behaviour for Limit, STOP-time ring redraw (section 10).

## 5. Physical key map (S = stock handler `0x80013520` etc.; physical labels NOT identified)
| Event | Stock meaning | Native |
|---|---|---|
| `0x05` / `0x85` | channel select / long: A+B, tb floor, run | R15 |
| `0x09` | toggles `s[0x130]` when `s[1]==1 && s[0xF9]==0` | R15 (toggle only; purpose of `s[0x130]` U) |
| `0x0D` / `0x0C` | timebase +1 / -1 (limits 30 / floor 3 with CH-B) | R15 |
| `0x8D` | long-press of `0x0D`: zoom handler `0x8002239C` | R23 |
| `0x0A` | AUTO event | local AUTO (remote denied) |
| `0x8A` | default setup (tb 0x10, masks 7) | R15 |
| `0x03` | SINGLE | R15 |
| `0x0F` | RUN/STOP | R15 |
| save / view keys | dispatch of `0x8001B854` / `0x8001EC04` not found in stock key handlers (only startup stub `0x800015AC`) | not wired; viewer reachable via `#REC` only |
Required physical observation: press each physical button once and log the produced event code (`key_last`, `#STATUS` key counters) to bind labels to codes; observe which button, if any, produces events whose stock handler is absent. No button identity is asserted here.

## 6. Frequency, saved record, probe — see section 1; details and registers in `docs/V10_STOCK_FUNCTION_INVENTORY.md` ("R24 updates") and `reconstructed_firmware/maps/v10_function_register.json`.

## 7. Power-key lifecycle (2A)
Stock `0x8001A1E4` polls PE11 on the 15 ms timer `0x80182904`: short press (<0x1E ticks, no other key) -> event 1; held >0x5A ticks -> event 0x81 plus the stock power-off sequence. Native `kp_service` runs `pk_step` from its own 15 ms timer with the same PE11 sample the keypad reads (read-only), counts short/long events, treats them as activity (I), and on long press sets `pk_req` only. `#STATUS` reports `PWRKEY_SHORT, PWRKEY_LONG, SHUTDOWN_REQ, SHUTDOWN_EXEC=0`; the display shows "PWR KEY LONG: SHUTDOWN REQUEST NOT EXECUTED". The power latch is never released, `V10_SHUTDOWN_ENABLE` stays off, no GPIO is written, no events are injected into the key mailbox (stock shares RAM with the keypad state; not replicated). PE11 polarity and the idle-auto-off interaction are unvalidated (auto-off still only records a request, as in R19).

## 8. System menus (2B)
Stock UI settings found: auto power-off enable `s[0x10B]` (900 s), battery bar/low, backlight (PWM, no UI writer traced), display/measurement item masks (no UI writer found), acquisition mode, frequency (read-only), saved records. Native exposes them read-only (`#STATUS`, `#SET?`, `#FREQ?`, `#REC?`). No persistent writes, no factory reset, no calibration modification; RAM-only changes only through the existing validated control paths. Menu structure of the stock UI beyond these items is not decoded (U).

## 9. Electrical settling — correction of the R23 wording
The R23 statement "no stock front-end/relay settling state machine exists" is withdrawn. Correct statement: `0x8001A1E4` (previously labelled `0x8001A1F0`) is the PE11 power-key machine, not a settling machine. No dedicated settling state machine was *identified* in the stock disassembly; that does not show that the hardware needs no settling, and the native firmware makes no such claim.
Stock timing/readiness mechanisms known (S, partly traced): 200 ms worker pacing (`0x8009E870`), AUTO stage timers, trigger-state timers, settings-restart flag `s[0xE8]`, and the front-end apply sequence gated by `fe_ready` (native re-applies the front end and discards captures taken before `fe_ready`, R). Not traced: any measurement discard after relay/gain changes, FPGA stabilisation polling beyond reg 0x0F bit 3 (U). Native adds no delays beyond these evidence-supported ones.
Required physical characterization (needs separate Operator authorization): (1) relay switching: step the coupling/range relays with a stable input and record the time until the first capture whose measured level is within tolerance; (2) gain changes: same with vertical-range steps; (3) FPGA measurement stabilisation: read regs 0x18/0x19 and sample statistics for N consecutive captures after each configuration change and find the discard count; (4) repeat across temperature/power states. Only after that should a discard/delay be added, with the measured value.

## 10. Blockers and next steps
1. STOP-time redraw/zoom rebuild from the ring (stock redraws on position change): next, trace the STOP redraw caller and whether FPGA read-out works while stopped (needs hardware).
2. Zoom window indicator in the main view: consumers of `s[0x145]` at `0x80014xxx`, `0x8001F9xx`, `0x8002217C` not decoded; next: disassemble `0x8002217C` draw path.
3. Limit: stale-record behaviour and a reachable timebase; next: find whether any `s[0x14]` index gives R<15 at another sampling clock; hardware observation.
4. `ef==0 && F4==1` count > 1536 refused; table B local-only (fails closed).
5. Frequency counter: unit/reference clock, amplitude gating (peak-diff >= 20, 1.5 s timer, `0x8000FC24`) not integrated; next: trace `0x80010198` and measure with a known input (hardware, authorization required).
6. Item-mask UI writers via computed offsets not excluded; next: scan for register-offset stores to `s[0x78/0xB8]`.
7. Saved records: key dispatch, the `0x801F1230/0x801F1298` 0x68-byte blocks, absence of checksum; next: search the key tables for callers via function pointers; observe physical buttons (section 5).
8. `[0x8009E314]` meaning; physical timing/relay settling (section 9).
9. Everything is NOT physically validated.
