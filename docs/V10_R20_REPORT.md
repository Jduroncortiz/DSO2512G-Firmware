# V10-R20 report - remaining stock functionality and boot-contract closure
Baseline `v10-r19` (711b7a2). Branch `v10-r20`. Nothing is hardware-validated; no hardware operation, flashing or push occurred. Tags: S stock-read, R reconstructed, H host/Unicorn-tested, I inference, U unknown.

## Implemented and offline-verified
| Item | State |
|---|---|
| Zoom key handler `0x8002239C` (`zoom_auto.c: zoom_key`) | R+H, Unicorn-equal over 300 random vectors (declined/popup/enter/leave). **Not wired** (see blockers). |
| AUTO timebase stage `0x80008430` (`auto_tb_step`) | R+H, Unicorn-equal over 300 vectors. **Not wired**. Native addition: counter transfer failure aborts the stage. |
| PE6 startup sequence | S-traced (high, low, high around timer/UART/SPI/PWM init); native reproduces it (`-DV10_NO_PE6_PULSE` disables). Electrical meaning U; shutdown stays disabled. |
| Watchdog policy | S feeders and 2 s period recorded; native: 1 s service, bounded recovery for recoverable APP_FAULT, no feed for unrecoverable. Interval 0xB re-applied as boot0 does. |
| Boot0 handover | S from donor boot region (structure/hashes only, nothing copied): see `V10_BOOT_AND_MEMORY_LAYOUT.md` R20 addendum. |
| Image tool guard | refuses a header whose bytes +4..+11 are `eGON.EXE` (boot0 takes a lock-programming path on that magic). |
| `start.S` | clears SCTLR.V itself. |
| Stack analysis | `make stack-check`: main bound 2,952 B vs 4,096 B stack (static bound, not a measured high-water mark); build target added. |

Regression at checkpoint 2: `make all undef-app` (no undefined symbols), `stack-check`, all host suites (hosttest, r5, r9, r10, r12, r13, r13wf, r13app, r14key, r14meas, r15key, r15meas, r16-r19, r19-life, r20-zoomauto), `arm_build hosttest-g3`, `check_dist.py`: pass. Frozen R8.1 hashes unchanged.

## Corrections to earlier documents
- `0x8001331C` / `0x8001C42C` are **not roll ring reads**. They are called from the column builder `0x80007DF8` (selected by `s[0xEF]`) and produce the persistent fast-timebase interpolation/overlay buffer (`0x801EA4D0`, `0x801EC028`) via `0x8001058C` (FPGA burst via `0x8000F7DC` around trigger position `s[0x48]`) and the float resampler `0x800064E0`. Earlier "roll ring fetch" labels are superseded.
- `0x80008430` is the AUTO **timebase stage**, `0x8002239C` is the zoom **key handler** for key `0x8D` (R17-R19 names were provisional).
- R19's statement that native omits the PE6 startup low pulse is superseded.

## Roll (P0A) - not completed
Established: the stock worker `0x8001747C` fetches with `0x8000F7DC` from ring start `s[0x44]-s[0x30]` (clamped >=0 in roll), already mirrored by `acq_ring_start`; display source choice is already mirrored by `build_waveform`. With `s[0xEF]==1` the worker uses 300 points copied from the display record `0x801B25C0`, not an FPGA read.
Blockers: (1) native does not run the stock roll-step worker fetch plus measurement pass; (2) relation of stock roll timer `0x8009E870` to native `t_roll` `0x801EA4A0` unproven; (3) buffer-path column index (columns read at `E0*fm`, fetched data starts at 0) unresolved; (4) `0x800064E0` resampler and its float helpers (`0x80022B48`, `0x800226B0`, `0x800224E0`, `0x80010720`, `0x80010964`) unread. `WF_ERR_ROLLSRC` stays for roll with `EF!=0 || F4!=0`. No raw export enabled for roll.
Next step: Unicorn-trace `0x8001747C` in roll with a stubbed `0x8000F7DC` to fix (3), then read `0x800064E0`.

## AUTO (P0B) - partial
Dispatcher at `0x800059xx-0x80005B5C`, states in `sb[5]`: 0 `0x80008568` (vertical stage; FPGA reg 0x12 hi/lo, thresholds 0x1C/0xE4), 1 `0x80008F6C`, 2 `0x80008430` (done), 3 `0x80008D90`, 4/5 finish; timers 0x1E8480, cancel via key checks, ends `0x8001D714(0xFF)`.
Blockers: states 0,1,3 and dispatcher transitions unreconstructed; semantics of FPGA regs 0x12/0x14/0x18/0x19 unidentified (no speculative reads wired). Next step: Unicorn-reconstruct `0x80008568` then `0x80008F6C`, `0x80008D90`.

## Zoom (P0C) - partial
Key handler done. Blockers: second-view builders `0x80022278` / `0x800222A0`, indicator `0x8002217C`, second-view timebase derivation and the key mapping of `0x8D` unreconstructed. Graphical magnification is deliberately not substituted. Next step: reconstruct `0x80022278` with the display-record layout.

## Timing (P0D), front-end bits (P0E), probe, keys, saved images - not advanced beyond R19
Exact blockers: P0D needs the frequency engine's time reference (engines `0x80006AD4`/`0x800066C8` read `s[0xE4]`-derived plan; not yet tied to sample rate); P0E needs all writers of shift bits 14/15/17/23 and modes 13/22 enumerated (refusal gates retained); saved-image record writer `0x8001B92C..0x8001BA0C`/reader and index `0x2F2000` unparsed (read-only browser not started); key 9 and remaining key mappings unchanged; probe presentation unchanged (no double attenuation, no new labels). Next steps respectively: trace `0x8000F3F0` timing constants; xref the shift-register writer; disassemble the record reader; map key table at the key dispatcher.

## Boot-contract status
Established offline (S): load/entry `0x80000000`, SVC with IRQ/FIQ masked, watchdog armed (0xB, fed), DRAM and clocks by boot0, MMU/caches left off by boot0, no checksum/compression/size check, header magic `eGON.EXE` at +4 is special. Hardware-dependent / unknown: BROM state, final CPU clock, PE6 level at entry and its electrical role, watchdog seconds, MMU effect (table equals stock by hash, activation unexercised), loader acceptance of our candidate. **No boot has been attempted.**
