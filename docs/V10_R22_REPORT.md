# V10-R22 — Native AUTO setup (branch `v10-r22`, private, experimental, NOT physically validated)

Evidence tags: **S** read from the stock disassembly, **R** reconstructed in C, **H** host/Unicorn-tested against the stock code, **I** inference, **U** unknown. Nothing in this revision has run on hardware.
No physical hardware, flash programming, full-flash image or release was involved. All Unicorn runs are reverse-engineering runs of stock routines with controlled isolated inputs; no instrument, FPGA or acquisition data is simulated.

## 1. Result in one paragraph
The stock AUTO setup (dispatcher `0x8000577C` with vertical stages `0x80008568` / `0x80008F6C` and timebase stages `0x80008430` / `0x80008D90`) is reconstructed as hook-based decision logic (`shared_f1c100s/src/auto_setup.c`, plus R20 `zoom_auto.c`) and compared with unmodified stock code in Unicorn on **3000 randomized single-step cases (8,635 checks, 0 differences)**. It is integrated into the native application as a bounded, non-blocking state machine (`app.c`: `app_auto_request/cancel/service`) that uses the existing FPGA transport, the existing settings transaction (`ctl_commit`), the existing front-end gate (`fe_ready`) and the display records of real captures. It is started only by the local key event `0x0A` (long press `0x8A` = repeat variant). There is no remote activation; `#AUTO?` is read-only, `#AUTO` is `#ERR,DENIED`.

## 2. Stock AUTO contract (Checkpoint A)
### 2.1 Call graph (S)
```
main loop 0x800157E0 -> auto_key 0x8000577C(key = s[0x12D] left over by the earlier key handlers 0x80010DD0, 0x8001C1A0, 0x800080A8, 0x80007F90, 0x8001C48C)
  monitor (s[1] != 4, timer 0x801F1E04): sel_ch(0) 0x8000F238, reg 0x12 via 0x8000F378 -> sb[0..1]; CH-B too when s[2]==1 && s[0x40]==1 -> sb[2..3]
  start  (key 0x0A, or 0x8A with s[0x131]==0, and s[1]==1): 0x8000BF1C, mode setup, 0x8001C0C4 (+0x8001C134 when s[2]==1), timers, popup "AUTO"
  running (s[1]==4): s[0x142]==0: total-time timer 0x801F1DE0 (0x7A1200 us = 8 s) or key 0x0F -> s[1]=1 (+ popup); then stage dispatch on sb[5]
     0 0x80008568 vertical CH-A -> (CH-B on? 1 : CH-A no signal? finish with s[0x14]=0x10 : 2)
     1 0x80008F6C vertical CH-B -> (A signal? 2 : B signal? 3 : finish)
     2 0x80008430 timebase from CH-A counter (R20) -> (CH-B off or record A span > 0x28 [then s[0x40]=0] ? finish : 3)
     3 0x80008D90 timebase from CH-B counter -> finish (s[0x40]=1 when record B span > 0x28)
     4 finish: hold variant -> state 5 with 2 s timer; else s[1]=1, 0x80019D7C(s[0x50]), 0x80019DEC(s[0x94]), popup
     5 hold: timer 0x801F1DEC expired -> restart at state 0 (repeats until a key event clears s[0x142]; see 2.5)
```
Hardware operations are confined to `sel_ch` (reg 2 bit 4 + command 8), the reg 0x12 / 0x14 reads and the trigger-word write `0x8000FC58`; everything else is decision logic on the settings image, which is why the logic is portable and Unicorn-testable (S/H).
### 2.2 FPGA registers 0x12 / 0x14 / 0x18 / 0x19 (S)
All four are **read-only in the stock firmware**: the only register-read wrapper `0x800153F4` is called with these constants from exactly `0x8000F384` (0x12), `0x8000F3E0` (0x14), `0x8000F3A0`/`0x8000F40C` (0x18), `0x8000F418` (0x19); no constant-register write of any of them was found.
| reg | reader | users | classification (evidence) |
|---|---|---|---|
| 0x12 | `0x8000F378(hi*, lo*)`: 16-bit word, `hi = word>>8`, `lo = word & 0xFF` | AUTO monitor, AUTO vertical stages (both channels), signal-presence check `0x8001BFE4` (`hi-lo > 0x19`), trigger-level helper `0x8001001C` (s[0x126]==3; **not AUTO**) | **amplitude**: ADC extremes (max, min) of the channel selected by reg 2 bit 4; thresholds 0x1C/0xE4 against the 0x80 mid-code (S), channel-specific via `sel_ch`. Bit fields beyond the two bytes: none used. Unit/latency: I (a register-latched window; no wait before the read in stock beyond the stage timers). |
| 0x14 | `0x8000F3D8(u32*)` | timebase stages `0x80008430`, `0x80008D90` | **frequency counter**: `ns = 200,000,000 / v >> 2`, picked against the 1-2-5 ladder; `v <= 1` means "no frequency" (S). Channel = the one selected by `sel_ch` before the read and the trigger source forced by the stage (S). |
| 0x18, 0x19 | `0x8000F39C` (reg 0x18, debug-print wrapper called from `0x8000A080` by the 0x801F1E1C timer); `0x8000F3F0` (both; returns 0 when reg 0x0F bit 3 is set; `freq = reg19 * 800000 / reg18`, scaled with 1/10/100 rules, caller `0x80010198`) | **not AUTO** | **frequency/period measurement pair** of a separate feature (S); neither is read by any AUTO routine. |
Native implementation: reg 0x12 and 0x14 are read through `fpga_ops.reg_read` (the existing transport) in `ah_ext`/`ah_ctr`; no register is written other than by the existing, evidenced `acq_sel_ch` (reg 2 bit 4 shadow + command 8) and `acq_write_trigger` (stock `0x8000FC58`). Regs 0x18/0x19 are not accessed by native code (no consumer). No unrestricted register access was added.
### 2.3 Vertical stage (S, R, H)
Per channel: `vsub` 0 selects the channel and starts the 100 ms stage timer; 1 (timer expired): reads reg 0x12 (max `hi`, min `lo`), `mid=(hi+lo)>>1`, ratio `VT[idx]*10/VT[idx-1]` (`VT` = 0x8002BD08 ladder), centre `c = clamp((pos+0x80)&0xFF, 0x1C, 0xE4)`; **clipped** = `hi>=0xE4 || lo<=0x1C` -> step toward lower sensitivity; **fits** = `hi-c, c-lo` scaled by the ratio below `(0xDA-c)*10`/`(c-0x26)*10` -> step toward higher sensitivity (until step 4 = idx 4); otherwise (not clipped, too large) **converged**. Steps 0..9 map to range idx `{8,7,6,5,4,9,10,11,12,13}`, position reset to 0 on each change, settle timer 200 ms (50 ms, `>>2`, unless the new idx is 9), at most 10 iterations (`sb[0xF]`). On convergence: if the step equals the previous converged step the stage returns at once; else `span10 = (max(hi,0x80)-min(lo,0x80))*ratio/10`; if `hi-lo > 13` the position is re-centred by `(mid-0x80)` (scaled by the ratio when `idx>5 && span10<0x8C`, in which case the range steps one more idx down), `flag = (hi-lo < 0x19)` (**no usable signal**) and, with `idx<=5` and `0x6C<mid<0x94`, step/idx are reset to 0/8. Stage 2 waits for the settle timer. Stock reads the ratio table at `idx-1`; native returns an error for `idx<1 || idx>13` instead of reading past the table.
### 2.4 Horizontal stage (S, R, H)
CH-A: R20 `auto_tb_step` (kept, now fed with the vertical mid value `sb[0x12]` as the trigger level written into `s[0x48]`, exactly as stock does). CH-B: `0x80008D90` = same structure with `s[0x40]=1`, `sel_ch(1)`, level from `sb[0x14]`; `v<=1` leaves `s[0x14]` unchanged (CH-A sets 0x0E). The timebase pick is **nominal** (`200e6/v` ladder, no physical timing validation). Initial timebase at start = RAM word `w20` (13, or 12 when `s[0x41]==1 && s[0xED]==0 && s[0xF9]==0`) = stock byte `0x8009E30C` (S).
### 2.5 Keys (S, I)
Key code = `8*(row-1) + (step+2)` (R14). AUTO start = code `0x0A` = row 2 (PD12), scan step 0; long press `0x8A`; cancel = `0x0F` (the RUN/STOP code: the stock RUN/STOP handler runs earlier in the chain and AUTO sees `0x0F` only while `s[1]==4`; inferred). Which printed button is `0x0A` is not in the firmware (U; needs the panel). **Key 9** (row 1, step 7): never compared by the AUTO dispatcher; in the native app it only closes the menu (no AUTO role found). Hold variant: `s[0x142]=1`; stock `0x80010DD0` (already native in `kp_get_event`) swallows the next key event and clears `s[0x142]` — this is the hold exit (S). The AUTO **trigger sweep** (`s[0x40..0x43]` trigger modes) is a different feature and untouched.
### 2.6 `s[0x78]` / `s[0xB8]` (S, I)
Writers: defaults `0x80012F14`/`0x80018E8C` (=7 / 7), persistent settings, menu toggle `0x80018914` (`s[0x78] ^= 1<<idx`, idx 0..0xD, idx 0xE = all `0x7FFF`/clear), zoom (save + zero, restore `0x8000BF3C`/`0x8002239C`). Readers: the worker `0x8001747C` (`s[0x78]!=0` gates the CH-B fetch at `0x800178B8` and CH-B measurement at `0x800177A8`/`0x800179C0`; `s[0x78]&0x1808` selects the top/base engine for A, `s[0xB8]&0x1808` for B). **Semantics: per-channel measurement-item enable mask (bit i = menu item i; `0x1808` = items 3, 11, 12 needing top/base) (I, strong)**. R22 correction (S-supported, no assumed meaning): the native **roll** worker fetches and measures CH-B only when `s[0x78] != 0` (`acq_session.roll_skip_b`). The normal (non-roll) path has no such gate in the stock code (no reader outside the worker) and is unchanged. Native has no measurement-item mask UI; defaults stay 7/7.
### 2.7 Settling and timers (S)
`0x801F1DE0` total 0x7A1200 us (8 s, not used in hold mode); `0x801F1DEC` stage 0x186A0 us (100 ms, CH-A/CH-B vertical read delay; also the timebase-stage wait 0x30D40 = 200 ms and the 0x1E8480 = 2 s hold); `0x801F1DF8` settle after a range change 0x30D40 (200 ms for idx 9) / `>>2` = 50 ms otherwise, initial 0xC350 = 50 ms at start; `0x801F1E04` monitor period. Units are the stock `0x80003E0C` units (3 ticks of a 3 MHz counter each = us). The blocking `0x8000A8DC(0x64)` at AUTO entry is a software delay with no hardware dependency found; native omits it (the stage timers carry the settling). **Electrical settling after relay changes (stock `0x8001A1F0`, gap `APP_GAP_SETTLE`) is still not reconstructed**: AUTO inherits the stock software timers only, which is the stock behaviour but not a validated analogue settling time.

## 3. Native AUTO (Checkpoints B–D)
* `auto_setup.c`: `auto_key` (dispatcher incl. start sequence, cancel/timeout, hold), `auto_vertical_step`, `auto_tbb_step`, `auto_monitor_step` (reconstructed, **not run natively**: its only consumer outside AUTO is the trigger-level helper `0x8001001C`, `s[0x126]==3`), position helpers `auto_apply_pos` (`0x80019D7C/DEC`: `/25` word), `auto_entry_pos` (`0x8001C0C4/0x8001C134`), `auto_zoom_exit` (`0x8000BF1C`).
* `app.c`: lifecycle `APP_AUTO_IDLE -> REQUESTED -> RUNNING -> DONE | NO_SIGNAL | CANCELLED | TIMEOUT | FAILED | REFUSED`; stage detail from `asb.disp` (`VERT_A, VERT_B, TB_A, TB_B, FINISH, HOLD`) and iteration `asb.iter`.
  * start gate: `phase==RUN`, native trigger machine, `s[1]==1`, menu closed, no zoom state (`s[0x145]`), **front end applied (`fe_ready`)** and a **valid waveform record of the current settings** (`wf_valid && wf_epoch==set_epoch`), else the request waits (bounded by the stock 8 s total time -> `REFUSED`).
  * every stage step: one `auto_key` call = at most one hardware access sequence; waiting is `timer_expired()==0` (non-blocking). Stages run only while `fe_ready`; the timebase/finish stages (which read the display records) additionally require a fresh record.
  * every step is **transactional**: derive/validate through `ctl_commit` before anything is applied; on validation failure the pre-step image and AUTO record are restored and AUTO ends `FAILED` with `s[1]=1`. A hardware transfer error (reg 0x12 / 0x14, `sel_ch`, trigger write) restores the settings image, **faults the application** (same as other capture errors) and ends AUTO `FAILED`; the FPGA registers already written are **not rolled back** and `fe_ready` is cleared so the front end and capture configuration are re-applied from the restored image.
  * `NO_SIGNAL` = stock "span < 0x19" flag on CH-A (and CH-B when enabled): finished, with the stock fallback timebase `s[0x14]=0x10`; no measurement is fabricated.
  * settings controls (`app_ctl_adjust`, hence also remote `#RANGE/#POS/...`) return `APP_ERR_AUTO_BUSY` while AUTO runs; other keys are ignored, `0x0F` cancels.
* USB: `#AUTO?` -> `#OK,AUTO,READONLY=1,STATE=...,STAGE=...,ITER=n,HOLD=n,RUNS=n,ERR=n,REMOTE=DENIED,VALIDATED=0`; `#AUTO` -> `#ERR,DENIED`; `#CAPS` lists `AUTO?`.
### Deliberate differences from stock
1. Non-blocking (one step per `app_step`); entry delay `0x8000A8DC(0x64)` omitted.
2. After cancel/timeout stock still runs one stage step; native stops.
3. Stage steps gated on `fe_ready` and fresh records (stock has no equivalent gate).
4. Vertical stage rejects range idx outside 1..13 (stock reads past the table).
5. Order inside the start sequence: native sets `s[0x142]` after the zoom exit succeeded.
6. Hook failures (native addition) end AUTO; stock hardware reads cannot fail.

## 4. Verification
* `make hosttest-r22-auto`: `tests/emu_diff_r22_auto.py` runs the **unmodified stock dispatcher** `0x8000577C` (with the real vertical, timebase, entry and position routines) in Unicorn; only register-read/select/timer/refresh/popup calls are stubbed and logged. 3000 cases (start 0x0A/0x8A, running with both hold values, cancel, idle, all `sb[5]`/`sb[6]` states, clipped/within/small-signal reg 0x12 pairs, random settings images, both channel layouts): settings image, AUTO record and the ordered call log are identical (369 cancel/timeout cases compared on the common prefix + `s[1]`). Failure-path checks: hook failure reported without state advance, out-of-table idx rejected, zoom-without-state refused.
* `make hosttest-r22-app` (30 checks): lifecycle with a fake register transport (scripted reg 0x12 word, deterministic sample bytes — **format vectors, not an instrument model**): request gating, start only after readiness, run to a terminal state, cancel, transfer-failure fault, refusals, hold request, read-only status, roll CH-B gate.
* All earlier suites pass: `hosttest`, `-r5`, `-r9`, `-r10`, `-r12`, `-r13`, `-r13wf`, `-r13app`, `-r14key`, `-r14meas`, `-r15key`, `-r15meas`, `-r16`, `-r17`, `-r18`, `-r19`, `-r19-life`, `-r20-zoomauto`, `-r21-roll`, `-r21-app`, `arm_build make hosttest-g3`. `tools/check_dist.py` OK (root and `v10_firmware/`). Frozen R8.1 hashes: 0 non-OK. `make all undef-app` -> "no undefined symbols"; `make stack-check` main bound 2,896 B of 4,096 B.
### Compiled ARM artifacts (private, local, not releasable)
| artifact | size | SHA-256 |
|---|---|---|
| `out/v10_app.elf` | 106,052 B (text 79,096, bss 47,252) | `35482413f089b80e8a1a854ffcfb94b6ad8066afa5ef465287d624b0cd8cfe96` |
| `out/v10_app.bin` | 79,096 B | `8d7238eb395ab668586ee98accc558d2b85289a6c4579dcdab0919e0216de884` |
| `out/LOCAL_ONLY_candidate/app_candidate.bin` (local stock-derived tables, NOT HARDWARE VALIDATED, NOT FOR INSTALLATION) | 79,128 B | `7a08861a3a2a1da11a415ddfbfa0acd64910da2cc5fdd2c34d54a95f14d9b51a` |

## 5. Not done / unresolved (exact blockers)
* **Physical key identity**: code 0x0A = PD12 row, scan step 0 (S); the printed button label needs the panel (U). Hold exit relies on the next key event (S, native `kp_get_event`).
* **Electrical settling** after relay/range changes: stock state machine `0x8001A1F0` / timer `0x80182904` not reconstructed (`APP_GAP_SETTLE`); AUTO uses only the stock software timers. Whether 50/200 ms suffice electrically is hardware-dependent (U).
* **Reg 0x12 latency/validity** after `sel_ch` and the exact ADC window (per capture vs. since last read) cannot be determined offline (U); native reads it exactly where stock does.
* **Records**: the stock display-record bytes `[4],[5]` of `0x801B25C0`/`0x801B2A76` are mapped to `wf_rec.stat_max/stat_min` (existing R13 mapping, S for the record layout, I for equality with the stock record at the instant of reading).
* **Monitor** (`sb[0..3]`) not wired (no AUTO consumer); the trigger-level helper `0x8001001C` and the frequency pair 0x18/0x19 feature `0x80010198` are unreconstructed and unrelated.
* **Measurement-item mask UI** (`s[0x78]` bits) not implemented; only the stock roll gate is.
* Secondary items (zoom key `0x8D` mapping, fast-timebase interpolation `0x8001331C/0x8001C42C/0x800064E0`) were not started.
* Nothing is physically validated; AUTO behaviour on a real signal is unknown.
