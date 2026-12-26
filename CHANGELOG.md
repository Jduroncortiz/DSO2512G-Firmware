# Changelog (technical, user-visible)

> **Experimental firmware. Not physically validated and not intended for general installation. Hardware evaluation must follow the documented backup, recovery qualification and controlled commissioning procedures.**

## develop (unreleased; cumulative native development line, NOT a release)
* Reconciled with the public `main` (R8.1 + MIT licence + CI) by a merge commit; no firmware source changed in the reconciliation.
* Verification split: frozen R8.1 checksum verification (`verification/verify_package.sh`, valid only for the R8.1 tree/tag) is separate from development verification (`verification/verify_development.sh`, CI `develop-ci.yml`): source-only compile, host regression, distribution check, optional local complete build with private stock input; physical qualification remains manual.
* Added `docs/WORKSPACE_LAYOUT.md` (branch governance, private workspace layout) and `docs/COMMUNITY_RESEARCH_BACKLOG.md` (CAL-01, COMPAT-01, COMMUNITY-01 — community reports, not validated).
* Frozen R8.1 `SHA256SUMS` is a historical record and is intentionally NOT regenerated for development changes.
* Stage 5 infrastructure (no firmware behaviour change): compiler-generated header dependencies and a build-flags stamp for `v10_firmware/Makefile` (Standard and DIAG); `verification/test_build_deps.sh`; `check_dist.py` closes `tests/vectors/` (only its README is permitted), removes the obsolete `cal_default_model.bin` pin, adds a binary-content check for the synthetic-LCD sentinel and distinct exit codes (1 refusal, 2 error); strict refusal tests; Stage 5-R1 corrections (dependency tests check every build's exit status and have a negative regression; `release_checksums.py` self-test isolated in its own temporary directory, exclusive output creation; binary sentinel detection independent of the first NUL offset); dependency tracking for `arm_build/Makefile` (g3; frozen R8.1 output hashes re-checked) with `verification/test_build_deps_arm.sh`; `verification/release_checksums.py` for release-specific manifests; CI run summary of passed/skipped tiers.

## V10-R22 (branch `v10-r22`, unreleased, private, experimental)
* Native AUTO setup: stock dispatcher `0x8000577C`, vertical stages `0x80008568`/`0x80008F6C` and CH-B timebase stage `0x80008D90` reconstructed (Unicorn-equal, 3000 cases) and integrated as a bounded non-blocking state machine on the native transport; local key 0x0A / long press 0x8A, cancel 0x0F; read-only `#AUTO?`, `#AUTO` denied; roll worker CH-B gate `s[0x78]`; FPGA regs 0x12/0x14/0x18/0x19 classified (read-only). Not physically validated.

## V10-R21 (branch `v10-r21`, unreleased, private, experimental)
* Native roll acquisition: stock roll worker fetch (plan Unicorn-equal), 50 ms display / 200 ms worker timers, roll display + measurement export over USB (raw samples stay unavailable), partial-window timing suppressed; dist check made launch-directory independent with a hash-pinned exception for the frozen R8.1 payload. NOT physically validated. See `docs/V10_R21_REPORT.md`.

## V10-R20 (branch `v10-r20`, unreleased, private, experimental)
* Zoom key `0x8002239C` and AUTO timebase stage `0x80008430` reconstructed (Unicorn-equal, not wired); PE6 startup pulse reproduced; watchdog recovery policy; SCTLR.V cleared in start.S; `make stack-check`; boot0 handover analysis; image tool refuses `eGON.EXE` header magic. Roll, full AUTO, zoom view, timing, front-end bits, saved-image browser remain open (see `docs/V10_R20_REPORT.md`). NOT physically validated.

## V10-R19 (branch `v10-r19`, unreleased, private, experimental)
* Native platform init (CPU clock, MMU table, watchdog policy, LRADC init, PE6 latch), new `start.S` and linker footprint assertions, gated battery model, shutdown lifecycle (opt-in, not executed), offline application-image tool and build-separation guard, boot/memory/flash documentation. NOT physically validated; no boot claimed. See `docs/V10_R19_REPORT.md`.

## V10-R18 (branch `v10-r18`, unreleased, private, experimental)
* Probe attenuation (display-referred), battery/idle model (no shutdown wiring), generator type 6 via local extraction, boot dependency inventory. NOT physically validated. See `docs/V10_R18_REPORT.md`.

## V10-R17 (branch `v10-r17`, unreleased, private, experimental)
* Native signal generator (local page, disabled by default, bit-exact table builder vs stock under Unicorn), read-only `#GEN?`, LCD status line. Probe, zoom and AUTO traced and documented, not integrated. NOT physically validated. See `docs/V10_R17_REPORT.md`.

## V10-R16 (branch `v10-r16`, unreleased, private, experimental)
* Native USB device subsystem in the standalone V10 app: MUSB driver (polled), CDC-ACM transport, coherent snapshot contract, native command protocol PROTO=2 (R8.1 subset + CAPS/STATUS/SET?/MEAS + remote configuration through the physical-key control path), PC utility `tools/dso_pc.py`.
* Main-loop 20 ms blocking delay replaced by a bounded USB-servicing wait. No stock code, no stock USB screen, no modified-stock revision. NOT physically validated; no USB enumeration has ever run on hardware.
* See `docs/V10_R16_REPORT.md`.

## V10-R9 (branch `v10-r9`, unreleased, private)
* Track A: new capture-control register layer (`acq_ctrl`), bounded acquisition session (`acq_session`), measurement accumulation loop (`meas_acc`), 64-bit EABI divide helpers and an application lifecycle target (`targets/v10_app`). Differentially checked against the stock routines in an ARM model; not hardware-validated. See `docs/V10_R9_REPORT.md`, `collaboration/`.
* Frozen R8.1 candidate, manifests, tag and Track B untouched.

## Developer Preview R8.1 — final publication assembly (no firmware change)
* Frozen R8.1 firmware source, payload, manifest and extension binary are unchanged (hashes in `COMPATIBILITY.md`/`BUILD_INSTRUCTIONS.md`).
* Licensing: MIT for original contributions (`LICENSE`, `LICENSE_SCOPE.md`); provenance rewritten.
* `lcd_init_seq.c` withdrawn from the archive (stock-derived); generated locally with `extract_lcd_init.py --c -o` (complete translation unit); Track A now needs a stock body for its LCD table.
* Legacy V9B4 command-parser implementation, maps, notes, linker scripts and build targets removed; `arm_build/Makefile` default target is `g3`.
* `verification/verify_package.sh` rewritten: explicit exit-status handling, marker plus status for tests, absolute path resolution, SKIPPED reporting, logs.
* Documentation corrections (stock-input needs, boot0 wording, CAP, programmer capability, snapshot coherence, MSC fallback / concurrency, installation warning); EEVblog announcement rewritten.

## Developer Preview R8.1 (this package)
* Frozen R8.1 modified-stock extension: 16 patch edits, 7,296-byte payload, application hash `033aa815…9c9c`.
* Fix: a `#MODE,LIVE` request accepted but not yet executed is cancelled by a disconnect, bus reset or mode change (a reconnecting host could otherwise leave the USB screen unasked).
* Opt-in non-modal CDC (`#MODE,LIVE`), stock MSC key fallback, `#MODE,MSC` refusal while LIVE.
* Bus-reset hook clears the stock speed-state byte so the max-packet table is recomputed after HS↔FS renegotiation.
* Backup-based full-flash image builder, read-comparison gate, baseline validator (offline tools).
## Earlier milestones (condensed)
* `#WAV3,1` versioned raw export; runtime full-speed descriptor correction; EP0 hook.
* Connection epochs; default-denied `#KEY`; `#MODE,MSC|CDC`.
* Standalone V10 drivers: LCD init (81 events), PWM backlight, UART2, SPI1/FPGA frames, burst sample reads, acquisition ring arithmetic, graphics.
* Scatter-table relocation and heap-base move to host an extension without touching stock RW/ZI.
* Evidence-class vocabulary (S/R/H/I/U/HW) introduced; legacy "V" renamed S.
Detailed per-iteration reports are kept verbatim in `docs/history/`.

## V10-R10 (local branch v10-r10, unpublished)
- Native timebase (reg 7), settings loader/defaults and apply_config sequence, ARM-model verified; app can leave NO_CONFIG only with a supplied settings image. Not hardware validated. See docs/V10_R10_REPORT.md.

## V10-R11 (local branch v10-r11, unpublished)
- Reconstructed the sampling-parameter derivation 0x800070F8 (tables recovered), the key-255 refresh chain, stock-default configuration; app now reaches RUN from stock defaults (offline only). Not hardware validated. See docs/V10_R11_REPORT.md.

## V10-R12 (local branch v10-r12, unpublished)
- Native front-end (shift chain, offset DAC, gain flags), software timers, capture/trigger state machine incl. roll state, readiness gate; all differentially verified against stock in the ARM model. Waveform/measurement/flash read not done. See docs/V10_R12_REPORT.md.

## V10-R13 (experimental, branch v10-r13, unpublished)
- Read-only SPI0 NOR driver (opcode 0x03 only), persistent settings and calibration retrieval (no write-back), native waveform pipeline (stock-equal column selection, spike filter, row conversion), native renderer, roll via envelope read-out (inference), raw-code measurement summary, shift-word gate for s[1] 6..9. Stock auto-calibration and flash-writing routines deliberately not implemented. See docs/V10_R13_REPORT.md.

## V10-R14 (experimental, branch v10-r14, unpublished)
- Key scanner and state machine reconstructed (stock-equal, 400 vectors), shared shift-word ownership documented and implemented, independent control menu with transactional settings changes and retained-vs-live waveform marking, nominal voltage and period/duty helpers, roll source selection per stock s[0xEF]/s[0xF4], stock functionality inventory. Correction: the measurement engine entry is 0x80006AD4 (called). See docs/V10_R14_REPORT.md.

## V10-R15 (branch `v10-r15`, unreleased, private)
* Stock main-key handler, trigger field identification, native SINGLE / trigger source, sweep, slope, level mode / horizontal position controls.
* Stock measurement engines `0x80006AD4`, `0x800061AC`, `0x800066C8` reconstructed (`meas_stock`), Unicorn-equivalent; linked into the app panel. Corrects R13/R14: engine is referenced; calibration gain is applied post-ADC in measurements.
* Not hardware validated. See `docs/V10_R15_REPORT.md`.

## V10-R23 (branch `v10-r23`, unpublished)
- Native fast-timebase interpolation (Unicorn-equal), native zoom with second view, PE11 key machine reconstruction (not settling), item-mask gating, USB INTERPRAW/BASIS=RESAMPLED/#WAV2,2. Not hardware validated. See `docs/V10_R23_REPORT.md`.

## V10-R24 (branch v10-r24, local, NOT physically validated)
- Fast-timebase STOP branch, normal-sample source 0x8001C42C, Limit state, zoom two-panel view, frequency counter read-out (read-only), read-only saved-record viewer, probe metadata, item-mask gating, PE11 power-key record-only integration, corrected settling documentation. See docs/V10_R24_REPORT.md.

## V10-R25 (branch v10-r25, local, NOT physically validated)
- Consolidation/evaluation milestone: startup milestone diagnostics (UART2/LCD/`#STATUS BOOT=`), DIAG build configuration, zoom window indicator (stock 0x8002217C), key-event diagnostics, SPI0 read-only audit tool, integration tests (115 app checks), reproducible evaluation-candidate tool, authoritative protocol reference, PC utility update, evaluation plan, key observation sheet. `docs/V10_R25_REPORT.md`.
