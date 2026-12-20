# V10-R9 report — native acquisition pipeline and application lifecycle (2026-12-20)

**Status: EXPERIMENTAL, compiled and linked, NOT hardware-validated, no flashable image.** Nothing here was run on a device. No data is synthesised anywhere in the code.

## 1. Exact baseline
Branch `v10-r9` (local, not pushed) from `main` @ `6461034d9afceafb8fc42f59b1dc17935229bb5f` (tag `v10-developer-preview-r8.1` untouched). Frozen R8.1 hashes re-verified after the work (application image `033aa815…`, payload `ef810aaa…`, public archive `91396669…`). V9/skysurf repository, R19–R21 and the joint plan were inaccessible; see `collaboration/J00_BASELINE.md`. Compiler: xPack GCC 14.2.1-1.1, `-Werror`. Stock input used only for verification and for generating the local LCD table: V2.0.5-III body `34ea72ac…be9a`.

## 2. Audit result that selected the scope
The public standalone firmware (Track A) was a bring-up target only: display, backlight, timers, UART, SPI1 link, status page. Missing, in order of consequence: (1) any capture control — `fpga_sample_read` existed but nothing configured, started, waited for or validated a capture; (2) the trigger/window register programming; (3) measurement accumulation; (4) an application lifecycle; (5) timebase/settings/calibration; (6) USB; (7) power. Evidence in the stock binary supports (1)–(4) at register level; (5) is only partly decodable (see §7), so the scope is **capture control + session + raw-statistics + lifecycle**, with the timebase explicitly left as the next blocker rather than guessed.

## 3. New functionality
| Component | File(s) | What it does | Evidence |
|---|---|---|---|
| Capture-control register layer | `shared_f1c100s/{include,src}/acq_ctrl.*` | `acq_setup_capture`, `acq_get_trigger_pos`, `acq_trigger_word/write_trigger`, `acq_reg2_compose/apply_reg2`, `acq_apply_window_regs`, `acq_cmd_{init,start,force_trigger}`, `acq_arm_reg/disarm_reg`, `acq_status`; exact float helpers `acq_f32_mul_trunc_u32`, `acq_f32_scale_sub1_to_u32` | S, R; **ARM-model differential** against stock (below) |
| Acquisition session | `acq_session.*` | one bounded capture cycle per channel: setup_capture → wait status bit1 (bounded) → trigger position (CH-A) → plan (`acq_plan_make`) → `fpga_sample_read`; validity flag, sequence counter, fault state with disarm, buffer ownership (caller memory; samples exposed only when `valid`), max/min raw readout `acq_read_maxmin` | R of S pieces; the *ordering* wait-then-read on the main path is I (stock main path does not wait) |
| Measurement accumulation | `meas_acc.*` | stock loop: Σ(b−128), min, max, 64-bit Σ(scaled(b−128)−offset)²; `meas_scale_from_s90 = s90/25` | S loop, ARM-model differential |
| 64-bit divide helpers | `aeabi_div.c` | `__aeabi_uldivmod/ldivmod` (portable core + EABI veneers) so `acq_plan_make` links | native; host + ARM-model tested |
| Application lifecycle | `targets/v10_app/{app,app_view,main}.c, app.h, v10_app.ld` | boot → LCD/backlight/UART → FPGA SPI init → stock-established link self-test (reg 0x11 ← 0x123456, read back; **DEV: compares**, stock only prints) → `APP_NO_CONFIG` / `RUN` / `FAULT`; scheduler tick `app_step`; raw-code trace and raw min/max/Σ display; read-only panel row sampling | R, I |
| Build/test | `Makefile` (`v10_app`, `undef-app`, `hosttest-r9`), `tests/test_r9_host.c`, `tests/emu_diff_r9.py`, `tests/emu_veneer_r9.py`, `tests/vectors/r9_vectors.txt` | | |

**Important limitation (blocker, not a bug):** without a configuration source the application stays in `APP_NO_CONFIG` and issues *no* capture-control writes. Stock builds the acquisition configuration from settings loaded from flash (format U) and programs the timebase through `0x8000FA28` (121 instructions, not reconstructed). I did not invent defaults. Consequently this firmware cannot yet acquire on hardware; what is delivered is the verified, bounded pipeline that a real configuration can drive (`app_set_config`).

## 4. Functions with evidence (full rows appended to `reconstructed_firmware/maps/v10_function_register.json`)
| Stock address | Name | Native | Verification |
|---|---|---|---|
| 0x8000F6AC | fpga_setup_capture | `acq_setup_capture` | 328 random cases: identical register writes and shadow byte; 72 cases outside the exactly-reconstructed float range (F′<1, F′≥2²⁴ …) are refused with **no** writes |
| 0x8000F660 | fpga_get_trigger_pos | `acq_get_trigger_pos` | 300/300 identical |
| 0x8000FC58 | fpga_set_trigger | `acq_trigger_word` | 300/300 identical |
| 0x80006AD8 loop | meas_amplitude (loop) | `meas_accumulate` | 200/200 identical (sum, min, max, 64-bit Σ²); scale constant 0x51EB851F ⇒ ÷25 (found because the first vector run failed with ÷10) |
| 0x8000F900 | fpga_apply_config | `acq_reg2_compose`, `acq_apply_window_regs` | instruction reading + unit test only (timebase call missing) |
| 0x80005F00 / 0x80009660 | fpga_arm / stop_if_timeout | `acq_arm_reg` / `acq_disarm_reg` | register part only |
| 0x800134F4 / 0x8001350C | status bit1 / bit0 | `acq_status` | access S, meaning I |
| 0x80011B34 | read max/min (from stock error strings) | `acq_read_maxmin` | transfer/wait only; stock loop waits unbounded |
| 0x800156F0–0x80015704 | boot link self-test | `app_init` | |
| 0x800005D0 | udivmod64 | `__aeabi_*ldivmod` | not a transcription |
"ARM-model differential" = the stock routines executed from the user's own stock body in a Unicorn ARM model with only the FPGA accessors intercepted (`tests/emu_diff_r9.py`); not an instrument simulation. The vectors contain behaviour on seeded random inputs, no stock code or data.

## 5. Source files changed
Added: `acq_ctrl.{h,c}`, `acq_session.{h,c}`, `meas_acc.{h,c}`, `targets/v10_app/*`, `tests/test_r9_host.c`, `tests/emu_diff_r9.py`, `tests/emu_veneer_r9.py`, `tests/vectors/r9_vectors.txt`, `collaboration/*`, this report. Modified: `v10_firmware/Makefile` (new targets, `all` now builds `v10_app` too), `shared_f1c100s/src/aeabi_div.c` (+30 lines), `reconstructed_firmware/maps/v10_function_register.json` (+13 entries), `CHANGELOG.md`, `PROJECT_STATUS.md`, `docs/ACQUISITION_PIPELINE.md` (R9 section). Nothing under `arm_build/`, `patcher/`, `manifests/`, `reconstructed_firmware/gen3_pcb1011/` changed.

## 6. Build and test results
```
export PATH=$XPACK/bin:$PATH
make -C v10_firmware STOCK_BODY=/path/body.bin lcd_bringup v10_app undef-app    # exit 0; "no undefined symbols"
make -C v10_firmware hosttest-r9                                                # ALL R9 HOST TESTS PASS (929,951 checks, ASan/UBSan)
python3 v10_firmware/tests/emu_veneer_r9.py out/v10_app.elf out/v10_app.bin arm-none-eabi-nm   # 0 mismatches (ARM-linked uldivmod/ldivmod and acq_plan_make)
make -C v10_firmware hosttest hosttest-r5 STOCK_BODY=…                          # ALL V10 / R5 HOST TESTS PASS
make -C arm_build g3 ; make -C arm_build hosttest-g3                            # unchanged: g3_ext_full.bin 09262f5b…, ALL GEN3 HOST TESTS PASS
```
| Artifact | Size | SHA-256 |
|---|---|---|
| `out/v10_app.bin` (.text 11,360 + .bss 6,180 B at 0x80000000) | 11,360 B | `7020d18b76f93f7b4ae914b5421915dc89958d8cbc475bca6fc119dca421c06c` |
| `out/v10_app.elf` | 21,264 B | `5aa74958ac907cbd2abe693b6fb623b1f961c894426fda18f31792ee83690d15` |
| `out/lcd_bringup.bin` (unchanged from R8.1 expectations) | 4,788 B | `00fbd7c28235eca747ee7d5a31c5c06ab5aced7a5c5bf98755ab753790f58cdb` |
`v10_app.bin` is a raw link image, **not** a flash image (no EXE/EXEC header) and contains no stock bytes except the locally generated LCD table, so it must not be redistributed (same rule as `lcd_bringup`). Clang was not run for R9. Windows/Docker not re-run.

## 7. Remaining stock dependencies and missing functionality
Not reconstructed (U): `0x8000FA28` timebase + `0x8009E2FC`; settings/flash persistence (SPI0 NOR) and calibration record (0x2B1000); main-loop trigger/AUTO/NORMAL/SINGLE state machine (0x8001B3B8–0x8001B6xx); stats post-loop normalisation (÷0x3F2…), RMS final formula, the other statistics routines; display waveform blocks (sinc interpolation 0x8002F56A…); key map and panel shift word; power latch/shutdown (PE6/PE11); USB stack; FPGA bitstream path. The standalone firmware therefore still depends on **boot0** (DRAM/clock) and on a configuration source that does not exist yet.

## 8. Hardware validation requirements (all outstanding)
SPI1 pin function/clock; reg 0x11 echo; meaning of 0x0F bit0/bit1 and whether done must be awaited on the main path; trigger-position relation; sample format and channel/interleave mapping; bounded wait lengths; timer cadence; LCD trace correctness; every register write sequence in §4 on a unit with an external programmer on hand. Nothing may be flashed without separate Operator authorisation.

## 9. USB review (R8.1 CDC → standalone), no change made
R8.1 CDC (Track B) depends on: the stock USB device stack and controller state (EP0 handler call site 0x800201D8, bus-reset hook, runtime descriptor rewrite), stock interrupt dispatch, the acquisition-worker call sites (WAV3 snapshot hooks at 0x8001747C callers), the stock key mailbox, and the extension region 0x81209000–0x81211000. For a standalone build: (1) a USB device-controller driver and ISR/vector plumbing are required (none exists; the standalone masks IRQs); (2) the CDC command/WAV code could be reused only behind an interface that replaces the stock hooks; (3) acquisition data would be exposed via `acq_session_samples()` with `rec.seq/valid`, and since USB would run in an ISR/other context the capture buffers need either a publish-on-complete copy or a double buffer — the present single-writer buffers are not safe for concurrent readers; (4) memory layout differs (0x80000000–0x80040000 image vs extension region in stock RAM). No critical defect in R8.1 was found; no new modified-stock revision is proposed.

## 10. Provenance
All new code is independently reconstructed from V10 (V2.0.5-III) instructions listed above, under the project's MIT licence. No skysurf source was imported or copied; only data equality for the 81 LCD events and the public summaries R05–R12 were consulted (credit: skysurf, H1BAN, Tim Schuerewegen, fpv191 as in NOTICE). Private repository access is not treated as permission to redistribute or relicense.

## 11. Next priorities
1. Reconstruct `0x8000FA28` (timebase) and the settings fields it uses, then add a configuration source (this is what unblocks `APP_RUN`).
2. Reconstruct the main-loop capture state machine (0x8001B3B8–0x8001B6xx) incl. SINGLE, then the statistics post-loop.
3. Settings/flash load path (read-only first) and the calibration record format.
4. Display waveform path (0x80022278 family) and key map.
5. Only then: power management and USB.
