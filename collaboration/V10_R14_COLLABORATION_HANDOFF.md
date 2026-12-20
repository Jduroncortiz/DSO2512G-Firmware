# V10-R14 collaboration handoff

No third-party source was used or copied; skysurf repository/plan were not available (not searched again). Evidence tags as in the R14 report.

## Candidates for shared V9/V10 code
| Area | V10 module | Shareable part | Keep board-specific |
|---|---|---|---|
| Key event handling | `keypad.c` | state machine (press on release, long press >50 ticks, auto-repeat set, 3-tick lockout, event byte format `code|0x40 PE|0x80 long`) | column/row pins, shift chain, beeper |
| UI state transitions | `app_key_event`, menu navigation | stock-evidenced navigation (toggle, next/prev, value ±, exit) | menu content |
| Acquisition settings management | `app_ctl_adjust`, `ctl_commit` | transactional derive-validate-commit-restart, epoch for retained vs live data | derivation constants (V10 tables) |
| Measurements | `meas_time.c` | nominal µV conversion (per-code step = vdiv/25), period/duty crossing algorithm | stock engines unreconstructed |
| Calibration corrections | `fe_offset_value` data flow | per-mille gain on the position term, µV offsets, 3.3 V 12-bit DAC | DAC register and bit layout |
| Waveform rendering | `wf.c`, `app_view.c` | column reduction and row conversion (stock-equal), renderer is native | LCD backend |

## Open questions
1. Meaning of stock key codes 3, 4, 5, 7, 0xA..0xF and physical button names.
2. Field↔label mapping for trigger options (s[0x40..0x43] vs `Rise/Fall/Auto/normal/Manual/CH1/CH2`).
3. Stock tails of the measurement engines (`0x80006AD4`, `0x800066C8`, `0x800061AC`) and Frq/T+/T-/TOP/Bas semantics.
4. Verified sample spacing for Hz; roll FPGA transactions; bits 14/15/17/23 of the shift word.
