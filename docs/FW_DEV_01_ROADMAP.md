# Native firmware functional roadmap (after FW-DEV-01)

Status of every item is **offline only**; nothing is physically qualified. Baseline: R25-R1 (Standard `be175b31…`, DIAG `b25a9bb0…`), unchanged and still the selected physical evaluation baseline. Detail per function: `FW_DEV_01_COVERAGE_MATRIX.md`.

## Done in FW-DEV-01 (candidate, unreleased)
| Item | Evidence | State |
|---|---|---|
| Zoom-window pan `CTL_ZPAN` / `#ZPAN` | writer = stock key handler `0x800145B8` (logical keys 6/8), step `tbz*1000/10` ps (`/25` if `s[0x140]==1`), clamp `±(main−tbz)*6000` | partial: RUN only, direction mapping native, physical keys unresolved |
| Ground-referred native fallback readout (CAL-01 F4) | `FW_DEV_01_CALIBRATION_INVESTIGATION.md` | done offline |
| Coverage matrix, calibration report, emulator interface reference, V9/V10 findings | `docs/FW_DEV_01_*`, `FW_EMULATOR_HARDWARE_INTERFACE.md` | delivered |

## Next candidate items (ordered by evidence readiness)
| # | Item | What is needed | Risk |
|---|---|---|---|
| 1 | **Unicorn equivalence check of the key-6/8 handler `0x800145B8`** (RUN and STOP, zoom on/off, `s[0x140]` 0/1) | stock body (private) + a harness in `tools/emu_diff/`; no firmware change | low; closes the "static read" caveat on the pan/hpos step and clamp |
| 2 | **Horizontal position: STOP variant** (`s[0x28]`, stock `0x80014A8C`) and fine step | item 1; then a native control that writes `s[0x28]` | low once item 1 passes |
| 3 | **Stopped-waveform pan/zoom** | stock evidence for how a stopped capture is re-read from the FPGA ring (or kept RAM-side); currently the native zoom view is rebuilt from a live capture only | **blocked** on evidence (no assumption made) |
| 4 | **Physical key identification** for logical codes 6/8 and `0x8D` | operator key table (`V10_PHYSICAL_KEY_OBSERVATIONS.md`) from a *physical* session; cannot be done offline | needs the instrument |
| 5 | Key 9 / `s[0x130]` consumer | unresolved in `V10_STOCK_FUNCTION_INVENTORY.md` | medium |
| 6 | Cursors, math, FFT, reference waveforms | **no stock evidence located**; do not invent | blocked |
| 7 | **F7 narrow guard** in `fe_offset_value` (negative `val` larger than the offset must not wrap to full scale) | needs the `fe_offset_value` Unicorn vectors to be re-run (private); unreachable with valid inputs so low urgency | low |
| 8 | Saved-record local navigation (read-only viewer over `0x2F2000` index / `0x2F3000` slots) | existing parser, UI work only | low |
| 9 | CAL-01 hardware phase | measure native vs stock readout with a calibrated source: separates software (F1–F3, stock behaviour) from AFE/FPGA causes | needs the instrument |

## Physical qualification still required for everything above
Boot to LOOP, LCD, keys, FPGA link, one real capture, zoom enter/exit and pan, measurement vs stock, USB enumeration, watchdog behaviour. Each remains a separate operator-controlled evaluation.

## Recommended next assignment
**FW-DEV-02: Unicorn-equivalence of the stock key-6/8 handler, then STOP-state horizontal position.** Reasoning: it converts the one static-read result of this assignment into a verified one, removes the direction/step uncertainty, and it uses only existing infrastructure.
