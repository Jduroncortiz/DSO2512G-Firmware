# FW-DEV-02 — response to the EMU-02 supplementary findings

Evidence tags: **D** direct from the stock V2.0.5-III disassembly / Unicorn-equal run (address given); **N** native source; **I** inferred; **U** unknown. Nothing here is physically validated. No firmware acquisition behaviour was changed to suit an emulator.

## 1. Layout findings (EMU-02 screenshots were not supplied to this session; conclusions come from the rendering source and a host render probe)

Both defects are **confirmed native firmware layout defects**, reproducible from source arithmetic alone (the glyph cell is 6·scale × 7·scale px, drawn opaquely, later draw wins; `gfx.c`). They are not LCD-model errors. They exist in the frozen R25-R1 image (unchanged code since R25-R1), which stays frozen; the corrections are in the FW-DEV-02 branch only.

| # | Defect | Cause (R25-R1 source) | Correction |
|---|---|---|---|
| 1 | RUN/status text overlaps `200US/DIV …` | header string `"RUN RUN F<frames> E<err>"` drawn at (4,4) **scale 2** (12 px/char). It is already 13 characters at frame 0 = 156 px, so it reaches x = 160, while the scale label starts at x = 150 (y 4–10) and the trigger text at x = 150 (y 13–19). Grows by 12 px per extra digit of `F`/`E`. | status = phase + mode only (≤ 9 chars = 108 px, x ≤ 112); `F<n> E<err>` moved to the status line at (216, 192) (17 chars max, ends at x ≤ 318, right of the 35-char status text which ends at x = 214) |
| 2 | `BOOT 0x077F` overlaps `FPGA LINK OK` | `main.c` drew the boot counter at (4,228) (rows 228–234) while the link line is at (4,233) (rows 233–239): 2 shared rows | boot counter at (4,225) (rows 225–231); skipped while the generator page is shown |
| 3 (found while checking) | `ZOOM TB a>b` label overlaps the trigger line | zoom label (250,14) vs trigger text (150,13, glyphs x ≤ 314) share rows 14–19 | label shortened to `ZM a>b` and moved to (262,4) (scale label ends at x ≤ 258) |
| 4 (found while checking) | stock-measurement line (y = 227) overlaps the link line (y = 233) by one row | line pitch 9 px from y = 192 | status lines re-pitched to 8 px (192, 200, 208, 216, 224); link line unchanged at 233 |

Verification: `tests/test_r25_nav_host.c` section E renders `app_view_draw` into a recording LCD backend and asserts that no two text glyph cells overlap (normal state, worst-case 9-digit counters, zoom active, frame 0). It failed on 1/3/4 before the corrections and passes after. The `main.c` boot line is outside `app_view_draw` and is covered by the arithmetic above only (rows 225–231 vs 233).

## 2. Acquisition readiness: the native predicate

**Register 0x12 is not the readiness gate.** Per the stock signal-present routine `0x8001BFE4` (**D**, differentially verified against Unicorn, `tests/emu_diff_r12_trig.py`), reg 0x12 is read every 500 ms (timer `t_sig`, first expiry immediately) only to compute a *signal-present* flag:
```
write reg2 bit4 <- channel select; write reg 0x01 (CMD) <- 0x08        ; 0x8000F238
v = read reg 0x12 ;  hi = (v>>8)&0xFF ; lo = v & 0xFF                   ; max / min of the selected channel (offset binary) - same max/min meaning as the 0x0A envelope burst
sig = (hi - lo > 25)                      [Manual level: sig = (lvl > lo && hi > lvl)]
```
`sig` changes one thing only: the Auto-sweep timeout (500 ms instead of 200 ms). Any value, including 0, is accepted; only a *failing transfer* is an error (→ FAULT). Skipped when `s[1]==4` (AUTO setup).

**What actually gates the capture** (`acq_trig_tick`, stock state machine `0x8001B314`, N + D). Ticks happen once per `app_step`; `s[0xEC]` is the state:

| Step | Condition / action | Register accesses | Evidence |
|---|---|---|---|
| 0. Pre-gates | `link_ok` is *display only* (reg 0x11 ← 0x123456, read back); front end applied (`fe_ready`): reg 0x1A and the shift-register/GPIO sequence; time source present | W 0x11, R 0x11, W 0x1A, front-end bit-bang | D `0x800156F8/0x80015700`, N `app_frontend_apply` |
| 1. Arm request | `s[0]!=0` (RUN or SINGLE) and `s[0xE9]==1` (set from `s[0xE8]`, which every settings refresh sets). Roll (`s[0xED]==1`) is a separate state 3 | on `s[0xE8]`: W CMD 0x02 | D `0x8001B314` |
| 2. State 0 → 1 | `acq_apply_config`: regs 2, 7, 5, 6 (arm), 8, 0x0E, CMD 0x02, 0x04, trigger regs (`FPGA_PROTOCOL.md`); timer `t_fill` = `s[0xD8]·(tb<100000 ? 2.0e6 : 1.2e6) / s[0xD0]` µs (pre-trigger fill) | writes only | D `0x8000F900` |
| 3. State 1 → 2 | `t_fill` expired → `t_to` = 5 ms (first cycle after a settings change, `s[0xEA]`≠0) else 500 ms if `sig` else 200 ms; **write CMD 0x40 (START)** | W reg 0x01 ← 0x40 | D |
| 4. State 2 (wait) | **read reg 0x0F every tick; bit 0 set ⇒ triggered/complete** | R 0x0F, mask `0x01` | D `0x8001350C` (bit semantics I) |
| 4a. Auto sweep (`s[0x41]==0`, `s[0]!=2`) | if bit 0 is still clear when `t_to` expires: **write CMD 0x80 (FORCE)**, timer restarts, repeat. Normal sweep (`s[0x41]==1`) and SINGLE never force | W reg 0x01 ← 0x80 | D |
| 4b. Complete | on bit 0: read reg 0x09 (trigger position; `p = v−4`, wrap `+trig_wrap` unless `flag_ed`; CH-B halves), store `s[0x44]`, `s[0xEC]=0`, `s[0xE9]=0`, toggle reg2 bit 7, event TRIGGERED | R 0x09, W reg 0x02 | D |
| 5. Sample transfer (only now) | per channel: reg2 bit3 ← pass flag, W 0x03 (start addr), 0x0B, 0x0C, **CMD 0x10 (LATCH)**; **poll reg 0x0F until bit 1 (mask `0x02`) is set** (1 ms steps, 2000 polls, else `FPGA_ERR_TIMEOUT` → FAULT); then burst: sample read `0x8A` path, or the max/min envelope burst `0x0A` (2 passes) for the main display | R 0x0F mask 0x02; bursts | D `0x800134F4` (bit 1), `0x8000F7DC` |

**Why the emulator sits at `WAITING FOR TRIGGER` with no bursts.** The firmware is parked in state 2: it has written START (and, in Auto sweep, FORCE every 200–500 ms) and keeps reading reg 0x0F, waiting for **bit 0**. No burst can occur until a model returns `reg 0x0F & 1` after START/FORCE; reg 0x12 can neither unblock nor block this. The model also needs `reg 0x0F & 2` after the LATCH command, and a burst source (`0x8A` / `0x0A`). Minimum model behaviour:

1. `reg 0x11` read-back of the last written value (display only).
2. After CMD 0x40 (reg 0x01): `reg 0x0F bit0 = 1` once the (modelled) pre-trigger fill has elapsed and a trigger condition exists, **or** after CMD 0x80 (FORCE). The simplest conforming model sets bit 0 on FORCE; with Auto sweep the firmware forces within 5 ms–500 ms.
3. `reg 0x09` returns a plausible ring index (any 32-bit value; `ring_size` bounds the use).
4. After CMD 0x10: `reg 0x0F bit1 = 1` (poll budget 2 s).
5. `reg 0x12` returns any 16-bit value (`hi<<8|lo` = max/min); `0x0000` is legal (sig = 0).
6. Burst endpoints return offset-binary bytes (128 = zero) of the requested length.

State transitions observed by the firmware (`img[0xEC]`): `0 →(arm, apply_config)→ 1 →(t_fill, START)→ 2 →(reg0x0F bit0)→ 0` + capture; the frame counter and `wf_valid` advance only after step 5 succeeds. Host evidence: `tests/test_r25_nav_host.c` and `tests/test_r22_app_host.c` use a fake transport returning `reg 0x0F = 3`, which is sufficient for a capture to complete (the same status word in the earlier R12/R13 differential tests).

U (not knowable offline): the real FPGA's timing of bit 0/bit 1, whether bit 0 is "triggered" or "ring full", and the physical meaning of the 0x10 command. Do not read them as hardware facts.
