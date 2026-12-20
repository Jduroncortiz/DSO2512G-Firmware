# Acquisition pipeline (V2.0.5-III)

Tags: S stock binary, R reconstructed (`v10_firmware/shared_f1c100s/src/acq_plan.c`, `fpga_sample.c`; `single_investigation/`), H host-tested, I inference, U unknown. Settings block base `s` = RAM 0x801B1FB8.

## Boot-to-acquisition sequence
`firmware_main` (0x800154C0): clock init → UART2 → SPI0 → lock block → (FPGA upload) → SPI1 init → `fpga_cmd_init` → watchdog → panel/LCD → calibration/settings load → self-test write → arm → main loop. In the main loop the worker `0x8001747C` is called conditionally from 0x8001589C and 0x80015A38.

## Worker `0x8001747C` (S, partly R/H)
1. Early exit if `s[0]==2` (single armed) or halfword `s[0xE0] > s[0xE2]`; clears two 0x68-byte result structs at 0x801F1230/+0x68.
2. Window `n = s[0xE2] − s[0xE0] + 1` points.
3. `s[0xEF]==1`: **no FPGA read**; fixed 300 points, copies existing buffers (0x801B25C0 +8), runs statistics. Not reconstructed.
4. Otherwise ring start `r4 = s[0x44] − s[0x30]` wrapped by `s[0x10]` (clamped to 0 instead of wrapped when `s[0xED]!=0 && s[0xEE]==0`) → `acq_ring_start`.
5. Read plan: `x = fix((float)n · *(float*)&s[0xE4])` (soft-float, truncating); `param = ceil(x/3000)`; `count = x/param` (≤ 3000); `[0x8009E360] = count`; `[0x8009E364] = count·25000/n`; `[0x8009E368] = s[0xD0]` (64-bit) if count ≤ 1024 else `((s[0xD0]/param)<<10)/count` → `acq_plan_make`. Stock performs no zero check (x==0 divides by zero); the reconstruction rejects it. Signed 64-bit divide 0x800005D0 is used.
6. Read: `0x8000F7DC(dst=0x801EDB80, start=r4, count, flag=0, param)`; if `s[2]==1` (CH-B enabled) and `s[0x78]!=0`: second call `(dst=0x801EF6D8, r4, count, flag=1, param)`. Buffers 0x1B58 (7000) bytes apart.
7. Post-processing: per channel the 0x4AE-byte images at 0x801B25C0 / 0x801B2A76 are copied; statistics routines 0x80006AD4 (and A/B variants 0x800066C8, 0x800061AC) run on the sample buffer (repeated when `s[0x78]`/`s[0xB8]` mask bit 0x1808 is set); sinc interpolation tables (0x8002F56A, 0x8002BFB6, 0x8002C5C4) feed the display waveform blocks.

## Buffers and display blocks
| Object | Address |
|---|---|
| Raw buffer 0 / buffer 1 | 0x801EDB80 / 0x801EF6D8 |
| Sample count word | 0x8009E360 (struct 0x8009E350 +0x10), max 3000 |
| Display block A / B | settings +0x608 / +0xABE (0x4B6 apart): 6-byte prefix + two 0x12C-byte arrays (A1 +0x60E, A2 +0x73A, B1 +0xAC4, B2 +0xBF0); computed by 0x80022278 (B only when `s[2]==1`) |

## Ring-buffer arithmetic (R/H)
Stock `sub` wraps modulo 2³²: the C uses unsigned subtract + cast (bit-exact). The stock performs a **single** wrap correction (result can stay negative / ≥ size); stock has no preconditions on size/index (DEV: `acq_ring_start_checked` refuses). 64-bit scaling uses signed arithmetic with truncation toward zero; `<<10` wraps (DEV flag only). Float conversions: `i2f` 0x800234E0 and multiply 0x8002361C stock; `f2u` 0x8002348C reconstructed for finite non-negative < 2³² (others take an undecoded path → returns 0, ok=0).

## Sample encoding
Statistics routine 0x80006AD4 treats each byte as unsigned offset-binary `b − 128` (min/max seeded −128/+128). So buffers hold 8-bit samples with 128 = zero (**S**, from code; not measured). Volts per count requires calibration (flash 0x2B1000) — **U**.

## Modes and limitations
Single (`s[0]==2`) → no read; mode byte 1 → 300-point path; CH-B second read only with `s[2]==1 && s[0x78]!=0`. Physical channel ↔ buffer mapping, interleaving, trigger position, sample timing: **U**. Freshness: the worker does not wait for a done flag; cadence plus run state decide, so freshness is not provable from stock code seen so far.

## V9 vs V10 differences
V9: little-endian reads, 0x7D0 increment, 0x1800 wrap, reg 0x0F readiness poll; V10: big-endian reads, timed delays only (see `FPGA_PROTOCOL.md`). Settings layouts differ: V1.3.0C base 0x8019D7A8 vs V2.0.5 0x801B1FB8; MOD V9B4 relocated its base +0x4000.

## SINGLE acquisition
`single_investigation/` reports on the mean-voltage anomaly in SINGLE mode (hypothesis credited to skysurf); static analysis only, with a binary regression script that needs your own stock body.

## R9 additions (V2.0.5-III, S/R; ARM-model differential, not hardware-validated)
* `fpga_setup_capture` 0x8000F6AC: reg2 bit3 ← flag; reg3 ← start index (ring-start/clamp/zero rule of 0x8000F6D4–F718, <<1 if chB, masked to 20 bits); reg0x0B ← f2u(F·(chB==0 ? 0.5 : 1) − 1.0); reg0x0C ← s[0xE2]−s[0xE0]+1; reg1 ← 0x10.
* `fpga_get_trigger_pos` 0x8000F660: reg0x09; unless s[0xED]≠0: −4 and, if negative, + word 0x8009E300; signed /2 if chB==1.
* `fpga_set_trigger` 0x8000FC58: reg0x05 = en<<17 | s[0x40]<<16 | hi<<8 | lo; (lo,hi) = (v, v+10) if en else (v−10, v), each clamped to 8..250.
* Status register 0x0F: bit1 is polled until set by the max/min reader 0x80011B34 (two passes, 2·n bytes each, n ≤ 500, error strings "read maxmin1/2"); bit0 gates the trigger-position read in the main loop (0x8001B578). Meanings are inferences (I).
* Boot: reg 0x11 ← 0x123456 then read back and printed (0x800156F0–0x80015704); fpga_arm(250) follows.
* Stats loop 0x80006AD8: scale = s[0x90]/25 (magic 0x51EB851F), Σ(b−128), min/max, 64-bit Σ(scale·(b−128) − off)².
* Not reconstructed: timebase 0x8000FA28, main-loop capture/SINGLE state machine, stats post-loop.

## R10 addendum
Configuration path: settings image (flash 0x2B0000 blob or stock defaults) -> acq_timebase_word -> acq_apply_config (reg2, reg7, reg5, 0x0E, 0x08, cmd 2, cmd 4) -> R9 capture cycle. See docs/V10_R10_REPORT.md. Unverified on hardware.
