# V10-R25 report — integrated native firmware evaluation candidate

> **R25-R1 note:** this document describes the frozen R25 baseline (`42982b9`). Audit findings on generator fault containment, application fault recovery, the watchdog budget wording (per boot), the distribution checker and the erase-sector count (24, not 23) are dispositioned in `docs/V10_R25_R1_AUDIT_REMEDIATION.md`; sections 7 and 8 below are superseded where they differ.

**NOT HARDWARE VALIDATED — NOT AUTHORIZED FOR INSTALLATION.** No physical hardware, flash, programmer or USB host was used. All evidence is static analysis, Unicorn/host tests with control-flow-only fakes and controlled numerical inputs (not an instrument model). Baseline `v10-r24` @ `782bca9`; cumulative local branch `v10-r25`; nothing pushed.

## 1. Scope
Consolidation and evaluation preparation only: no new reconstruction workstream, no new modified-stock revision, no bootloader work, no full-flash image.

## 2. Integrated review — defects found and fixed
| Finding | Action |
|---|---|
| Zoom window indication in the main view missing (stock `0x8002217C`) | implemented as two edge lines (`app_view_zoom_window`), arithmetic tested |
| No first-boot observability independent of USB | milestone mask, UART2/LCD/`#STATUS` reporting (section 5) |
| DIAG build link failure (initialised static in `.data`; flat image requires empty `.data`) | zero-initialised, linker ASSERT now passes |
| R24 report stated native key 9 toggles `s[0x130]` | **incorrect**: `app_key_event` has no main-view key-9 case; `ctl_main_key` is called only for 0xF/3/5/0x85. Documented as unwired; purpose of `s[0x130]` unknown |
| No tool-checked SPI0 read-only property | `tools/audit_ro.py` (`make audit-ro`) |
No working subsystem was redesigned. Stack check, undefined-symbol check and all earlier suites unchanged in result.

## 3. Remaining acquisition items
| Item | Result |
|---|---|
| Redraw retained capture while stopped | display-only changes (e.g. probe ratio) redraw from the retained record without acquisition, test-verified. Re-render **from the FPGA ring** while stopped (stock behaviour) not established → deferred to hardware-assisted work |
| Zoom rebuild while stopped | native zoom is built from the retained record; stock rebuild from the ring not established → deferred |
| Zoom window indication | done (3.1) |
| Retained-capture ownership | retained record is owned by the application, bound to `set_epoch`; changes needing new data bump the epoch → "RETAINED: OLD SETTINGS", measurements invalid, no hidden re-acquisition (tests O) |
| Measurement validity after config change | `sm_epoch != set_epoch` ⇒ invalid; failed hardware transaction clears validity (tests N) |

## 4. Acquisition-mode matrix
Labels: **I** implemented, **V** offline-verified (stock-equivalence/format vectors or host tests), **U** unsupported, **H** hardware-dependent. Nothing is physically validated.
| | Normal | Roll | Fast-interp | Normal-sample column source | Zoom | AUTO | Limit |
|---|---|---|---|---|---|---|---|
| Entry / exit | timebase above roll threshold / any timebase change | timebase ≥ roll threshold, `plan` (R21) | fast timebases (R23) | within Normal when plan selects it (R24) | long press `0x8D` toggles (needs valid state) | key `0x0A`, local only; ends at completion/failure/any key | stock Limit state; no waveform, entered by setting |
| RUN/STOP | I,V | I,V (stop retains) | I,V (STOP branch) | follows Normal | follows underlying mode | RUN only; stop cancels | stop retains nothing new |
| SINGLE | I | not applicable (stock refuses in roll) | I | I | via underlying | not applicable | not applicable |
| Trigger | FPGA trigger regs from settings | roll: free-run | FPGA trigger, interpolated display | as Normal | as underlying | AUTO selects source/level during stages | n/a |
| Acquisition owner | app_step state machine (ses) | same | same | same | none new: zoom is a second view of the retained/live record | AUTO owns settings during stages | none |
| Capture validity / freshness | `st.valid`, per-frame; stale after epoch bump | per column | `interp` flag; raw not exported | per column plan | inherits | inherits | invalid |
| Retained behaviour | kept on stop, marked old after epoch change | kept | kept | kept | kept; zoom window drawn on main | settings changes by AUTO bump epoch | message state |
| Display | 300-column trace | scrolling | resampled 300 columns | columns from plan | main + zoom panels, two edge lines | normal view + banner | no-waveform banner |
| Measurement basis | stock engines on ring-derived columns (nominal volts) | ditto | interpolated columns (flagged) | ditto | main record | after AUTO completes | N/A |
| USB export | `#WAV2/#WAV3` with flags | yes | resampled only (`INTERPRAW=0`) | yes | `#WAV2:2` second window | status only (`AUTO` denied remotely) | status |
| Config change | display-only → redraw; others → epoch bump, new capture needed | same | same | same | window off-range → refused | any key cancels | — |
| Fault behaviour | acquisition failure → no valid capture, snapshot retained, retry/fault policy (7) | same | same | same | same | fails closed, settings left as last transaction | — |
| Restrictions | stock ring read while stopped not established (H) | long-timebase behaviour H | coefficient table local-only; accuracy H | unit/ref clock H | no pan key | not verified against stock-time behaviour H | stale-record reachability H |
| Status | I,V (vectors), H | I,V,H | I,V,H | I,V,H | I,V (2-view arithmetic), H | I,V (stage engine),H | I (limited),H |

## 5. Boot-contract review and startup diagnostics
See `docs/V10_NATIVE_EVALUATION_PLAN.md` sections 1–2. Outcome: candidate header is the stock structure, never `eGON.EXE`; body flat at `0x80000000`; image 95,368 B occupies 24 4-KiB sectors from `0x30000` (R25-R1 correction of the earlier 23; end exclusive `0x47488`, aligned end `0x48000`) (limit `0x140000`); beyond-image flash is not assumed free. Milestone bits ENTRY…NOR_FAIL (0..13) are reported on UART2 (`MS <NAME>`, one `MS CATCHUP` line summarising pre-UART milestones), on the LCD (`BOOT 0xHHHH`) and in `#STATUS BOOT=`. All reporting is bounded, uses existing interfaces and adds no GPIO/FPGA writes. A DIAG configuration (`-DV10_DIAG`, separate banner and hashes) adds `D CAP/D LASTERR/D PHASE` lines.

## 6. Key-event diagnostics
UART `KEY 0x…`, `#STATUS KEYLAST=`, `PWRKEY_*` counters; no firmware change is needed to record labels (`docs/V10_PHYSICAL_KEY_OBSERVATIONS.md`).

## 7. Fault-containment review
| Failure class | Behaviour (offline-established) | Not established offline |
|---|---|---|
| Peripheral init failure (clock/timer/LCD/PWM) | park without feeding the boot0-armed watchdog ⇒ reset; visible reset loop (`MS CATCHUP` repeats) | watchdog timeout seconds |
| FPGA link not verified | unrecoverable: feeding stops ⇒ watchdog reset (deliberate) | |
| Acquisition failure | `wf_err/last_err`, no valid capture shown as live; published USB snapshot not overwritten (publish only on a valid capture; test N) | |
| Failed settings transaction | validity cleared; RAM settings restored to the previous values. **This is RAM restoration only, not hardware rollback**: the FPGA/relay state after a partial failed transfer is unknown | actual hardware state |
| Invalid/stale capture | flagged `RETAINED: OLD SETTINGS`, measurements invalid, exported with validity flags | |
| Unsupported mode | refused, fails closed | |
| USB failure | `USB_FAIL` milestone; local operation continues | host behaviour |
| NOR read failure | `NOR_FAIL`; defaults, read-only | |
| Watchdog policy | APP_FAULT with link verified and <5 recoveries: feed once per ~1 s and attempt `app_clear_fault`; 30 healthy ticks restore the budget; after 5 consecutive failed recoveries feeding stops ⇒ reset. So a persistent fault yields a reset loop of at most ≈5 s between resets (plus the boot time), which is intentional and observable on UART; no recovery path disables the watchdog | whether the instrument recovers cleanly from repeated resets |
Failed hardware configuration cannot produce valid-looking measurements (validity cleared at transaction start).

## 8. Generator safety review
Output disabled at init (`gen_init`, enable=0); the table is loaded with output disabled; generator keys are gated by `gen_hw_ok`; `#GEN` and remote activation denied; unsupported waveform types refused; faults never touch generator state; register ownership coherent (shared `acq_hw_shadow`, `reg6` bits GEN_R6_OUT/GEN_R6_TBL vs acquisition bit 0; tests N count writes). **Limitation (hardware-dependent):** during APP_FAULT a running generator keeps its last hardware state and cannot be disabled from the page until recovery; after a watchdog reset the output state is whatever boot0/FPGA reset leaves (unknown). No output was produced; no new waveform modes.

## 9. Memory and stack report (from the real ARM link, linker map of the evaluation build)
| Item | Bytes |
|---|---|
| `.text` (code + rodata + local tables, flat image) | 95,336 (0x17468) |
| `.data` | 0 (asserted) |
| `.bss` | 50,148 (0xC3E4), `__bss_start 0x80017468` … `__bss_end 0x8002384C` |
| `.ttb` (16 KiB aligned, `0x80024000`) | 16,384 |
| exception stacks (UND/ABT/IRQ/FIQ, 4×256 B) | 1,024 (`0x8003EC00..0x8003F000`) |
| SVC stack | 4,096 (`0x8003F000..0x80040000`); static bound 3,056 B (default and DIAG) |
| `g_app` | 27,808 (map symbol size 0x6CA0): acquisition buffers bufA/bufB 3,000 each; fw/zfw 3,414 each; nsbuf (normal-sample) 3,072; env0/env1 600 each; wfa/wfb/zwfa/zwfb 1,203 each; saved-record work 2,048 + view 1,752 + index 508; image row 345 |
| `g_usb` | 22,280 (map symbol size 0x5708): two snapshot slots of 8,752 each, protocol, CDC and measurement-unit state |
| Framebuffer | none (LCD written directly); no heap; no DMA buffers |
| Reserved / free | 1,972 B pad between `.bss` end and TTB; `0x80028000..0x8003EC00` = 90,112 B unused |
| Total RAM used by the image | ends at `0x80028000` (160 KiB) + 5 KiB stacks, inside 32 MiB DRAM |
Stack: static call-graph bound with conservative indirect-call treatment (422 address-taken functions); **no measured high-water mark exists**, none is claimed. The linker has ASSERTs for overlap (none triggered); no overlap was found.

## 10. Persistent storage review
Only `nor_ro.c` references SPI0; it issues the single command byte `0x03` (read); no write-enable/erase/program/status-register/format/auto-init path exists (`make audit-ro`: "audit_ro OK"). Settings/calibration loading and saved-record enumeration/parsing/viewing use that reader; calibration data is never modified; saved records are shown distinctly from live data ("SAVED RECORD … NOT LIVE"). Local saved-record navigation is **not** integrated (stock key dispatch not decoded); the USB-controlled browser (`#REC`) is retained. No persistent write exists.

## 11. Power, protocol, build
Power: LRADC init, battery gating, PE11 events and shutdown-request reporting retained; `V10_SHUTDOWN_ENABLE` stays off, latch never released, PE6 meaning unverified.
Protocol: `docs/V10_NATIVE_PROTOCOL.md` is the authoritative native reference. `tools/dso_pc.py` supports the R21–R25 commands (wav2, freq, auto(denied), gen(status), boot, rec) and requires a real instrument; no simulation; no claim of compatibility with other PC applications; VID/PID 0x0483:0x5740 remains ST's and its distribution restriction is unresolved.
Reproducible build (`v10_firmware/BUILD.md`, `tools/make_eval_candidate.py`), two clean builds byte-identical, toolchain xPack GCC 14.2.1-1.1:
| Artifact (built from a clean tree, two builds byte-identical) | Bytes | SHA-256 |
|---|---|---|
| native app `v10_app.bin` (local only) | 95,336 | `b940aba0da27cc21fdc6e32d6989e57fe91671042f56c4711628e2bddfe1b268` |
| local candidate `app_candidate.bin` (header + body) | 95,368 | `cb7a7c13b29a1dca9f67454e8398e55309467a678148b9a2d6abc69f20c8a9ac` |
| DIAG app | 95,624 | `24ae2beb98ae291b9ba28ec421397f59cd3333a8e664103372d1f03092d38401` |
| DIAG candidate | 95,656 | `7c04d6f58b5071fd8027915fcef049c61ca8a914ac0670ad50f32355f1cec2f4` |
Stock body `34ea72ac…be9a`; generated resources `lcd_init_seq.c e8ce36f5…`, `gen_rom_table.c 3b95c52a…`, `interp_tab_b.c 82a2b060…`. Without the stock body the build omits local tables and differs (93,440 B text).

## 12. Hardware qualification, key sheet
`docs/V10_NATIVE_EVALUATION_PLAN.md` (HW1–HW5, no installation authorized) and `docs/V10_PHYSICAL_KEY_OBSERVATIONS.md`.

## 13. Verification
All host suites pass (r16 7,078 checks; r23-app 115; r13app 81; r15meas 215,003; r14meas 7,805; r22-auto 8,635; r23-interp 5,695; r24-norm 5,085; r24-freq 3,425; r24-rec 15; r23-pwrkey 4,000 cases; others as R24), `hosttest-g3` pass, `make all undef-app` "no undefined symbols", stack OK, `audit-ro` OK, `check_dist.py` OK from `v10_firmware/` and repo root, frozen R8.1 hash check 0 differences.

## 14. Candidate limitations and hashes
Hashes/sizes: section 11 and `BUILD_MANIFEST.json` in the local evaluation directory (source commit recorded there; the code is identical in later documentation-only commits).
Limitations: not hardware validated; boot acceptance unproven; watchdog seconds, PE6, BROM state unknown; no persistent settings; generator state during faults/resets undefined; Limit stale behaviour, stopped-ring re-render, frequency-counter units, relay settling and calibration accuracy hardware-dependent; USB VID/PID unresolved.
