# V10 physical key observation sheet (R25) — operator worksheet

Purpose: bind the decoded key **event codes** to the **physical buttons** of the instrument. No physical label is asserted anywhere in the firmware or documents: the stock handlers were recovered by event code only. This sheet needs **no firmware change**: the native application already reports every decoded key event read-only (UART2 line `KEY 0x000000NN`, and `#STATUS ... KEYLAST=<decimal code>`). Observation is performed only on a unit that has been separately authorized for native evaluation (stage HW4/HW5 of `V10_NATIVE_EVALUATION_PLAN.md`); nothing here authorizes installation. On the **stock** firmware the same event codes exist but are not reported; use the stock handler table below for expected behaviour.

## Event-code structure (S: stock scanner `0x80012698`, native `keypad.c`)
Base code `= 8*(row-1) + (step+2)`, row 1 = PD11, row 2 = PD12, codes `0x02..0x11`. PE11 held at the moment of the event adds `0x40` (modifier). A long press adds `0x80` (event repeats are not generated). So each physical button can produce up to four codes: `N`, `N+0x40`, `N+0x80`, `N+0xC0`.

## Worksheet
For each row: press the button (or combination) once, short (<0.5 s) and once long (hold ~1.5 s), read the code, record the label printed on the button and the observed effect. "Native" = what the native firmware does with the code today.

| Code | Stock meaning (S) | Native today | Physical label | Observation required to resolve |
|---|---|---|---|---|
| `0x02` | opens/toggles the on-screen menu (`s[0x131]`) | opens menu; closes it when open | ? | which button opens the menu; confirm second press closes it |
| `0x03` | SINGLE (mode 1, not roll) | SINGLE | ? | label; whether it arms and stops after one trigger |
| `0x04` / `0x0B` | range + / − (selected channel) | A/B range step | ? | which direction each button gives; vertical range label shown |
| `0x05` | channel select (needs CH-B mode) | channel select, popup CH1/CH2 | ? | label |
| `0x85` | long press of 5: A ↔ A+B, timebase floor 3, run | same | ? | confirm long press on the same button as `0x05` |
| `0x06` / `0x08` | menu/gen-page value up / down; generator cursor left/right | same | ? | which buttons; cursor behaviour on the generator page |
| `0x07` | opens generator page from the menu | opens page (output stays disabled until enabled locally) | ? | label; **do not enable output during this check** |
| `0x09` | exit page / menu; in main scope stock toggles `s[0x130]` when `s[1]==1 && s[0xF9]==0` | exits menu/page; **in main scope not routed** (consumer of `s[0x130]` unidentified) | ? | label; on the stock firmware, any visible effect of pressing it in the main view (this is the open "key 9" question) |
| `0x0A` | AUTO start (dispatcher `0x8000577C`) | AUTO (local only) | ? | label; AUTO stages visible |
| `0x8A` | long press of AUTO: repeating AUTO until next key; also "default setup" handler per stock | repeating AUTO | ? | confirm long-press code and which of the two stock behaviours occurs on the stock firmware |
| `0x0C` / `0x0D` | timebase − / + | timebase step | ? | which is faster/slower; label |
| `0x8D` | long press of base `0x0D`: zoom toggle (handler `0x8002239C`) | zoom toggle | ? | confirm the long press of the **same** button as `0x0D` produces `0x8D`; zoom indicator visible |
| `0x0F` | RUN/STOP (cancel while AUTO runs) | RUN/STOP | ? | label |
| `0x10` / `0x11` | vertical position + / −; menu next/previous item; gen value up/down | position step | ? | direction; label |
| `0x42` / `0x43` | probe ratio quick toggle A / B (PE11 modifier of codes 2/3) | probe toggle (display only) | ? | which key with PE11 held; is PE11 a physical key or a modifier line |
| `0x45` `0xCE` `0x4E` `0x47` | trigger source / sweep mode / slope / level-mode quick toggles (stock handler `0x8001C48C`; the mapping from physical button + PE11 to these codes is not established) | same | ? | codes produced by the PE11 combinations; label of PE11 |
| `0x4A` / `0x4F` | coupling A / B | coupling | ? | combination required |
| `0x49`, `0x4B`, `0x44`, `0x4C`, `0x4D` | present in stock tables (`0x8001C48C` neighbourhood), meaning not decoded | ignored | ? | press every remaining button with PE11 held and record any code not listed here |
| saved-record navigation | stock save/view routines (`0x8001B854`, `0x8001EC04`) have no decoded key dispatch | none (viewer is USB-controlled: `#REC`) | ? | on the stock firmware, find the button/menu that saves and views an image and record the event codes; then the dispatch can be wired |
| PE11 short press | event 1 (stock `0x8001A1E4`, `<0x1E` 15 ms ticks, no other key) | counted (`PWRKEY_SHORT`), no action | ? | confirm PE11 is the power button; short press has no effect on the native firmware |
| PE11 long press | event `0x81` + stock power-off sequence (`>0x5A` ticks) | counted (`PWRKEY_LONG`), `SHUTDOWN_REQ=1`, banner on screen; **nothing executed** | ? | confirm the press length that produces the request; the unit must **not** switch off (latch is never released) |

## Procedure (HW5 key stage)
1. Connect UART2 (3.3 V, 115200 8N1; wiring as in `docs/history/UART_DIAGNOSTICS.md`, receive only — the instrument transmits, nothing is sent to it) or read `#STATUS` over USB after each press.
2. Press one button short, record `KEY 0x…`; press the same button long, record the second code; repeat holding PE11 (if it is a separate control) and record.
3. Record label, code, observed on-screen effect, and whether the stock firmware (separately) shows the same effect.
4. Anything that produces a code not in the table above, or an expected code that does not appear, is the finding to report; do not infer a label from a code.
