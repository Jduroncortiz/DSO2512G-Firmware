# FW-INT-01 — Front-Panel Key Reference, R1 (corrected)

Supersedes `FW_INT_01_FRONT_PANEL_REF.md` (FW-DEV-03, `9519bd34`).
Baseline: FW-DEV-03-R1, branch `feature/fw-dev-03-r1-integration-fixes`, from `9519bd34a1fb32dd1e523419b0d5283b7499b1c1`.
R1 changes **no key code, key-scan or key-dispatch behaviour**. Every statement below is traced to source. Physical button labels are NOT established by source and are marked UNRESOLVED.

Evidence labels: **S** = source behaviour (file/function given); **U** = unresolved physical label or emulator-specific timing; **C** = corrected since FW-DEV-03 reference.

Rules: drive only the emulated GPIO (PD17/PD18/PD19 shift chain, PD11/PD12 rows, PE11 modifier). Do not bypass the key handlers. Do not modify the emulator.

---

## 1. Electrical contract (S)

| Line | Port/bit | Role |
|---|---|---|
| Data | PD17 (0x20000) | 24-bit serial data, shared with the analogue front end |
| Latch | PD18 (0x40000) | Latch pulse after 24 shifted bits |
| Clock | PD19 (0x80000) | Shift clock |
| Row 1 | PD11 (0x00800) | Input, high when a key connects to an active-low column |
| Row 2 | PD12 (0x01000) | Input, same |
| Modifier | PE11 (0x00800 on port E) | Input; adds 0x40 to emitted key codes (`keypad.c` `pe11`) |

The low byte (bits 0–7) of the shared shift word is the column drive. Bit (step−2) is driven low during scan step `step`. `kp_scan` (`keypad.c:9–23`) walks steps 2..9.

## 2. Key codes and column masks (S)

Key code = 8×(row−1) + step, for step 2..9. Column mask = the low-byte bit that must be **low** to select that key.

| Code | Row | Step | Column mask | Code | Row | Step | Column mask |
|---|---|---|---|---|---|---|---|
| 0x02 | PD11 | 2 | 0x01 | 0x0A | PD12 | 2 | 0x01 |
| 0x03 | PD11 | 3 | 0x02 | 0x0B | PD12 | 3 | 0x02 |
| 0x04 | PD11 | 4 | 0x04 | 0x0C | PD12 | 4 | 0x04 |
| 0x05 | PD11 | 5 | 0x08 | 0x0D | PD12 | 5 | 0x08 |
| 0x06 | PD11 | 6 | 0x10 | 0x0E | PD12 | 6 | 0x10 |
| 0x07 | PD11 | 7 | 0x20 | 0x0F | PD12 | 7 | 0x20 |
| 0x08 | PD11 | 8 | 0x40 | 0x10 | PD12 | 8 | 0x40 |
| 0x09 | PD11 | 9 | 0x80 | 0x11 | PD12 | 9 | 0x80 |

With PE11 high at the event tick, the emitted code is code + 0x40 (`kp_step`, `keypad.c:38, 43, 45`). Long press sets bit 0x80 (`kp_step`, `keypad.c:45`). Long press with PE11 high is therefore 0x80 | code | 0x40.

## 3. Key-scan state machine (S, corrected)

`kp_step` (`keypad.c:25–51`) runs only when the key timer expires. `kp_service` (`app.c:319–339`) calls it once per `app_step`.

| State | Condition | Result |
|---|---|---|
| 0 idle | Scan. If a key is found: store key, enter state 1, cnt=0 | No event |
| 0 idle | No key found | Set `img[0x140]=1`, cnt_c=0 |
| 1 held | Row still high, cnt ≤ 50 | Increment cnt, keep waiting |
| 1 held | Row still high, cnt > 50 (cnt reaches 51) | **Long-press event** (code \| 0x80), enter state 3 |
| 1 held | Row low (release) | **Short-press event** (code [+0x40 if PE11]), enter state 2 |
| 1 held, repeat | `img[0x131]==0`, `img[1]==1`, code ∈ {0x06, 0x08, 0x10, 0x11} | Repeat event **every tick** while held (state returns to 0 and rescans). First event beeps |
| 2 post-release | Lockout, cnt increments, returns to 0 after cnt > 2 | No event (3-tick lockout) |
| 3 wait-release | Waits for row low | No event |

Event consumption: `kp_get_event` (`keypad.c:52–58`) returns and clears the pending event. If `img[0x142]` is set (AUTO hold), the next event is swallowed and `img[0x142]` is cleared.

**Key timer (S):** `app.c:322` sets the timer to 15,000 units. Each unit is 3 Timer1 ticks at 3 MHz (R21 report), so one expiry is 45,000 ticks = 15 ms of virtual time. The long-press threshold is 51 expiries ≈ 765 ms.

## 4. Virtual-time requirements (C)

These replace the earlier instruction-count figures. The firmware is timed by Timer1 expiry only. Instruction counts are emulator-specific and are not part of the contract.

1. **Prerequisite.** Keys are not scanned until `kp_on`, `fe_inited` and `pd`/`now` are set. These are set once the app is in RUN and `app_frontend_apply` has succeeded (`app.c:99–107, 319–321`). Wait for `MS FE_READY` and the main loop before any key sequence.
2. **Short press.** Hold the row low for at least one full expiry (15 ms virtual) so a scan tick sees it. Release for at least one full expiry so state 1 sees the release. Expect the event on the release tick.
3. **Separation.** Leave at least 4 expiries (60 ms virtual) between the end of one press and the start of the next, to clear the 3-tick lockout.
4. **Long press.** Hold for at least 52 expiries (≥ 780 ms virtual) so cnt exceeds 50. The event fires while the key is still held. Release afterwards without expecting a second event.
5. **Repeat keys.** Hold for N expiries to get N events, only in settings state with the menu closed.
6. **Clock source.** Timer1 timing is taken from `f1c100s_timer.h`; the 3 MHz tick rate is from the R21 report and is not re-verified here. The emulator must advance it deterministically with the instruction stream. The mapping from virtual time to instructions is **U** (emulator-specific).

## 5. Main-scope keys (menu closed) (S/C)

All main keys are ignored while the menu is open, except the menu keys in §6 (`app.c` `app_key_event`).

| Code | Confirmed action (source) | Gate | Observable | Notes |
|---|---|---|---|---|
| 0x02 | Opens the menu (`s[0x131]=1`) | Menu closed | LCD menu | §7 |
| 0x03 | SINGLE acquisition (`s[0]=2`) via `ctl_main_key` | `s[1]==1`, `s[0xED]==0` | `#SET?` RUN=2 | Settings epoch not bumped |
| 0x04 | A RANGE +1; B RANGE when `s[0x12E]` and `s[2]==1` | `s[0]≠0` | `#SET?` / LCD menu | Bumps epoch |
| 0x05 | CH select toggle (`s[0x12E]`) | `s[2]==1` | `#SET?` SEL= | Not gated by menu in native `CTL_CHSEL` (menu flag cleared temporarily) |
| 0x06 | No main-scope action | — | — | §8 |
| 0x08 | No main-scope action | — | — | §8 |
| 0x09 | **No main-scope action** (C) | — | — | Closes the menu when open. `ctl_keys.c:45–46` contains a stock toggle of `s[0x130]`, but `app_key_event` has no main-scope case for 0x09, so the native build never reaches it. The earlier claim that 0x09 toggles `s[0x130]` does not hold for the native build (checked against `app_key_event`) |
| 0x0C | TIMEBASE −1 | Not in menu | `#SET?` TBIDX= | Bumps epoch |
| 0x0D | TIMEBASE +1 | Not in menu | `#SET?` TBIDX= | Bumps epoch |
| 0x0B | A RANGE −1 (or B) | `s[0]≠0` | LCD | Bumps epoch |
| 0x0F | RUN/STOP toggle | Menu closed | `#STATUS` RUN=, `KEY 0x0000000F` | Epoch not bumped: retained capture kept (§6.1) |
| 0x10 | A POS +1 (or B POS when CH2 selected) | — | LCD menu A POS | Position change |
| 0x11 | A POS −1 (or B POS) | — | LCD | Position change |
| 0x85 | Long 0x05: **CH mode toggle** A ↔ A+B | Menu closed | `#SET?` CHMODE= | Forces RUN (`ctl_keys.c:57`). Clears `s[0x20]` and `s[0x28]` (`ctl_keys.c:54`). Disable only when `s[0xF9]==0`. Bumps epoch |
| 0x42 | Key 0x02 + PE11: A PROBE cycle 1X→10X→100X | PE11 high | LCD | Quick toggle (S) |
| 0x43 | Key 0x03 + PE11: B PROBE cycle | PE11 high | LCD | Quick toggle (S) |
| 0x45 | Key 0x05 + PE11: TRG SRC toggle | `s[2]==1` | LCD | Quick toggle (S) |
| 0x47 | Key 0x07 + PE11: LVL MODE toggle | — | LCD | Quick toggle (S) |
| 0x4A | Key 0x0A + PE11: A COUPLING toggle | — | LCD | Key 0x0A is the AUTO start code (§9) |
| 0x4E | Key 0x0E + PE11: TRG SLOPE toggle | — | LCD | Quick toggle (S) |
| 0x4F | Key 0x0F + PE11: B COUPLING toggle | `s[2]==1` | LCD | Quick toggle (S) |
| 0xCE | Long 0x4E: TRG MODE toggle | — | LCD | Quick toggle (S) |

Codes not listed here are either not wired natively or belong to AUTO, zoom or other features that are out of R1 scope.

### 5.1 RUN/STOP side effects (S)

`app_ctl_adjust(CTL_RUNSTOP)` sets `epoch=0` (`app.c:465`). `ctl_commit` keeps the retained capture when the buffer-defining fields are unchanged, so the capture identity (`CAP`, `RESULT_ID`) survives STOP. This matches the retention rule in the DSP timing contract.

## 6. Menu-open keys (S)

| Code | Action when menu open | Source |
|---|---|---|
| 0x02 | Close menu (`s[0x131]=0`) | `app.c` menu branch |
| 0x09 | Close menu | `app.c` menu branch |
| 0x07 | Open generator page (`gen_page=1`, menu cleared). Subsequent keys go to `app_gen_key` and are not used in R1 | `app.c` menu branch |
| 0x10 | Next menu item (wraps after 31) | `app.c` menu branch |
| 0x11 | Previous menu item (wraps) | `app.c` menu branch |
| 0x06 | Value up: `app_ctl_adjust(menu_item, +1)` | `app.c` menu branch |
| 0x08 | Value down: `app_ctl_adjust(menu_item, −1)` | `app.c` menu branch |
| Other codes | Ignored (main keys are blocked while the menu is open) | `app.c:618` |

### 6.1 Menu items (S, `app.h` `CTL_*`, `app_view.c` `draw_menu` names)

| Index | Label | Value 6/8 behaviour |
|---|---|---|
| 0 | RUN/STOP | Toggle (direction ignored) |
| 1 | TIMEBASE | ±1 index |
| 2 | CHANNELS | Toggle A ↔ A+B |
| 3 | A RANGE | ±1 |
| 4 | A POS | ±1 position step |
| 5 | A CPL | Toggle DC/AC |
| 6 | B RANGE | ±1 |
| 7 | B POS | ±1 (refused unless CH2 enabled) |
| 8 | B CPL | Toggle (refused unless CH2 enabled) |
| 9 | SINGLE | Starts single acquisition |
| 10 | SEL CH | Toggle selected channel (refused unless CH2 enabled) |
| 11 | TRG SRC | Toggle CH1/CH2 (refused unless CH2 enabled) |
| 12 | TRG MODE | Toggle normal/Auto |
| 13 | TRG SLOPE | Toggle Rise/Fall |
| 14 | LVL MODE | Toggle Auto/Manual |
| 15 | H POS* | Horizontal offset (§8). Refused while zoom is on |
| 16 | A PROBE | Cycle 1X/10X/100X |
| 17 | B PROBE | Cycle |
| 18 | Z PAN* | Zoom pan (refused unless zoom on) |
| 19 | CUR SHOW | Cursor visibility |
| 20 | CUR SEL | Cursor selection |
| 21 | CUR MOVE | Cursor position |
| 22 | CUR CH | Cursor channel |
| 23 | MATH | Enable math (needs both channels) |
| 24 | M OP | Cycle ADD, SUB12, SUB21, MUL, DIV |
| 25 | M SCALE | Display scale index 0..18 |
| 26 | M POS | Display offset −10..+10 half-divisions |
| 27 | FFT | Enable FFT |
| 28 | FFT CH | Toggle A/B (B needs CH2) |
| 29 | FFT SIZE | 256 / 512 / 1024 (clamped 0..2) |
| 30 | FFT WIN | Toggle RECT/HANN |
| 31 | FFT DC | Toggle KEEP/REMOVE |

The asterisk in "H POS*" and "Z PAN*" is kept from the firmware labels. Its meaning is not defined in source (U).

## 7. Menu entry and exit (S)

- Open: press 0x02 with the menu closed. `s[0x131]=1` (`app.c`). The LCD draws the menu (`app_view.c` `draw_menu`).
- Close: press 0x02 or 0x09 while the menu is open.
- There is no USB field for the menu flag. Observe it on the LCD only.

## 8. Context-dependent keys 6 and 8 (C)

- **Menu open:** value adjust of the selected item (§6).
- **Menu closed:** no native action. Stock code (`0x8001425C`) pans the horizontal offset with keys 6/8, but the native `app_key_event` does not route 6/8 in the main scope. The horizontal offset is reachable only through the H POS menu item.
- Direction for H POS (`app.c` `CTL_H_POS`): in RUN, +1 (key 6) moves the offset negative and −1 (key 8) moves it positive. In STOP the sign is inverted. When stopped, the change is a navigation of the retained capture (`nav_stop`), not a settings change.

## 9. AUTO start and zoom (S, out of R1 scope)

Code 0x0A starts AUTO (`app_auto_request(0)`). Code 0x8A is the hold variant. Code 0x8D is zoom. Neither is used in the R1 sequences. Note that 0x0A with PE11 is the A COUPLING quick toggle (0x4A), so AUTO and coupling share a key when PE11 is held.

## 10. PE11 and the power-key machine (S, integration condition) (C)

`kp_service` (`app.c:324–334`) also runs the power-key state machine from PE11, independently of the keypad. Consequences:

- A PE11 long press sets `pk_req` (shutdown **request** only, not executed). The LCD shows "PWR KEY LONG: SHUTDOWN REQUEST NOT EXECUTED" (`app_view.c:247`).
- A PE11 short press increments `pk_short`.
- The UART prints `PWRKEY SHORT` or `PWRKEY LONG (request only)` (`main.c:149`).

**Rule:** keep PE11 low for every sequence in §11 except the explicitly marked quick-toggle diagnostics. Expect `PWRKEY` lines during those diagnostics.

## 11. Concrete GPIO sequences (C)

Each step gives the row, the column mask that must be low, the hold and release expiries (§4), and what to check. Physical labels are not implied.

**Common preconditions:** app in RUN, `MS FE_READY` seen, PE11 low, menu closed unless stated.

### 11.1 RUN/STOP
1. Query `#STATUS` and note `RUN=`.
2. Press code 0x0F: PD12 with mask 0x20 low, for 1 expiry. Release for 1 expiry.
3. Expect UART `KEY 0x0000000F`. Expect `#STATUS RUN=` to change (1↔0, or 2 if SINGLE was armed). Expect the LCD header to flip RUN/STOP.
4. Expect the `CAP=` field (`#CUR?`, `#MATH?`) to be unchanged after STOP, and `#CUR?` NAVAIL to stay in the retained-capture set (`YES`, `LIVE`, `STALE` or `NORMALSAMPLE` per state).

### 11.2 Menu entry and exit
1. Press code 0x02: PD11 with mask 0x01 low, for 1 expiry. Release for 1 expiry.
2. Expect UART `KEY 0x00000002` and the menu visible on the LCD.
3. Press code 0x02 again (same mask) to close. Expect `KEY 0x00000002` and the menu gone.
4. Alternative close: code 0x09 (PD11 mask 0x80). Expect the menu gone, and **no** TIMEBASE, RUN or other settings change.

### 11.3 Menu navigation
1. With the menu open, press code 0x10 (PD12 mask 0x40) three times, one press per 4 expiries. Expect the LCD `>` highlight to move three items down (index 3, A RANGE).
2. Press code 0x11 (PD12 mask 0x80) three times. Expect the highlight back at index 0.
3. Press code 0x11 once more. Expect index 31 (FFT DC) (wrap).

### 11.4 Timebase and vertical range
1. Menu closed, RUN state. Press code 0x0D (PD12 mask 0x08): expect `KEY 0x0000000D`, `#SET?` TBIDX +1 and TB_NS changes. Expect the settings epoch to advance. Retained-capture availability is then reported by `#CUR?` NAVAIL (`STALE` is one of its values). Re-acquire with RUN.
2. Press code 0x0C (PD12 mask 0x04): expect TBIDX −1.
3. Press code 0x04 (PD11 mask 0x04): A RANGE +1 (B RANGE when CH2 is selected). Check the LCD menu A RANGE value.
4. Press code 0x0B (PD12 mask 0x02): A RANGE −1.
5. Press code 0x10 (PD12 mask 0x40): A POS +1. Press code 0x11 (PD12 mask 0x80): A POS −1.
- Gate: all of these require RUN, not AUTO. Expect `APP_ERR_GATED` if AUTO is running.

### 11.5 Mathematical operation selection
1. Enable CH2 first: long press of code 0x05 (PD11 mask 0x08) held ≥ 52 expiries. Expect `KEY 0x00000085`, `#SET?` CHMODE=1. This also forces RUN.
2. Open the menu (code 0x02). Move to MATH (index 23): press 0x10 23 times, or 0x11 nine times (31→23).
3. Press code 0x06 (PD11 mask 0x10) to enable MATH. Expect `#MATH?` EN=1.
4. Move to M OP (index 24): press 0x10 once. Press 0x06 repeatedly. Expect `#MATH?` OP= to cycle ADD → SUB12 → SUB21 → MUL → DIV → ADD. Check UNIT= tokens: UV, UV, UV, MV2, MILLIRATIO.
5. `#MATH?` reports `STATUS=` as `OFF` while math is disabled, otherwise the DSP error name (`dsp_err_name`), plus `CAP=` and `CAPVALID=`. A valid result needs `CAPVALID=1`.

### 11.6 FFT channel, size and window
1. Menu open. Move to FFT (index 27): press 0x10 27 times, or 0x11 five times (31→27).
2. Press code 0x06 (PD11 mask 0x10): FFT EN=1. Expect `#FFT?` EN=1.
3. Move to FFT CH (index 28): press 0x10 once. Press 0x06: CH=B (needs CH2 enabled, else gated).
4. Move to FFT SIZE (index 29): press 0x10 once. Press 0x06: SIZE=512, press again: SIZE=1024, press again: clamped (no change).
5. Move to FFT WIN (index 30): press 0x10 once. Press 0x06: WIN=HANN. Press 0x08: WIN=RECT (any direction toggles).
6. Move to FFT DC (index 31): press 0x10 once. Press 0x06: DC=REMOVE.
- Expected `#FFT?` fields are in `FW_DEV_03_R1_PROTOCOL.md`. Check `FREQ=NOMINAL` only when the capture is undecimated (`param == 1`), per the timing contract.

## 12. Confirmed versus unresolved (summary)

| Item | Status |
|---|---|
| Electrical contract, code formula, column masks | S |
| Scan state machine, debounce, long/repeat timing | S (timer period: S; instruction-to-time mapping: U) |
| Main-scope action of each code | S (source). Physical labels: **U** |
| Key 0x09 main-scope action | **None natively** (C) |
| Keys 6/8 in the main scope | **None natively** (C) |
| 0x85 gating and RUN side effect | S (C) |
| PE11 coupling to the power-key machine | S (C) |
| Menu entry 0x02, exit 0x02/0x09 | S (C, previously omitted) |
| H POS* / Z PAN* asterisk meaning | U |
| Physical button identities for all codes | **U** (needs the panel) |
