# V10-R13 collaboration handoff (V9/V10 common algorithms)

Scope: algorithms that are hardware-independent and may be shared by a V9 and a V10 firmware. No third-party source was copied; skysurf R02–R04 remain evidence only (no licence assigned on anyone's behalf). Evidence tags S/R/H/I/U as in the R13 report. The J00 plan/repo remains unavailable.

## Candidates for a shared, hardware-independent layer
| Algorithm | Native module | Status | Notes for a V9 port |
|---|---|---|---|
| Column reduction of a long buffer to 300 columns (per-column min/max, no interpolation, n=f2u(k·fm)−f2u((k−1)·fm)) | `wf.c: wf_cols_from_buffer` | S/R/H (stock-equal) | pure function of (buffer, window, float fm); needs only a truncating float multiply |
| Envelope→column mapping (2 B/column min,max; channel mapping by s[2]/s[1]/flag) | `wf_cols_from_maxmin` | S/R/H | the transport (`acq_read_maxmin`) is V10/FPGA-specific: keep separate |
| Spike filter + row conversion (255−code, offset clamp [1,254], span shrink, continuity) | `wf_rows` | S/R/H | pure integer; likely the only part common to a V9 display path if V9 uses the same record layout (U) |
| Measurement accumulation (Σ(code−128), Σ scaled², min/max) | `meas_acc.c` | R/H (loop only) | tail (double math) not reconstructed |
| Raw-code summary (pk-pk, mean, RMS, AC-RMS) | `app_view.c` | native, not stock rounding | trivial, replace once the stock tail is known |
| Calibration record parse and plausibility check | `nvm_cal.c` | S/R/H | record format, 500..1500 check, defaults 990000/1000 |
| Read-only NOR read (0x03 + 24-bit) | `nor_ro.c` | S/R/H | SoC-specific transport (F1C100s SPI0); the command sequence is generic |
| Trigger mapping / roll state machine | `acq_trig.c` (R12) | S/R/H | pure state machine |

## Keep separate (hardware-specific)
FPGA burst transport and register map, SPI0 controller, shift-register front end, LCD window-stream backend, key scan (shift-word bits 0..7 + PD11/PD12).

## Open questions for collaborators
1. Is `0x80006AD8` live in any V9/other image (it is unreferenced in the 648,160-B V2.0.5-III body)?
2. Stock voltage/time axis scaling and the LCD drawing routine (consumer of the row records).
3. Frequency/period/duty algorithms (callers of the histogram detector `0x800061AC` at `0x80017748…`).
4. Units of calibration offsets (µV, I) and gains (per-mille, I).
