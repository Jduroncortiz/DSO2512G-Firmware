# V10-R11 report — sampling-parameter derivation, stock-default configuration path

Status: **implementation + offline verification only. NOT hardware validated; no physical acquisition has been performed or is claimed.**
Baseline: `v10-r10` @ `a1edaa0` (app 12,260 B). Branch `v10-r11` (local, not pushed). `main`, tag `v10-developer-preview-r8.1` and the frozen R8.1 files are unchanged.

## 1. Result in one paragraph
The "missing table" was an ordinary rodata table and the "unreconstructed" routine was only the tail of a larger function: the derivation starts at **0x800070F8** (0x8000745C is an interior label) and ends at 0x80007DF4. It is now reconstructed (`acq_derive`), together with the stock refresh chain that runs it after both the flash loader and the default init. **Stock defaults now produce a complete, valid acquisition configuration** and the native app leaves the no-config state and reaches its acquisition execution path (offline: host + ARM-model; never on hardware).

## 2. Newly reconstructed (evidence)
| Stock | Native | Evidence |
|---|---|---|
| 0x800070F8–0x80007DF4 sampling parameters | `acq_derive.c` | full disassembly read; 3000 ARM-model differential vectors (incl. 346 zero-divisor cases) 0 mismatches; the ARM-compiled object code run in the model on 900 vectors 0 mismatches |
| tables 0x8002BBE8 (36 × 8 B: 1,2,5 × 10^k ns/div, 1 ns .. 500 s) and 0x8002BD08 (14 × 4 B: 500, 1000, 2000, 5000 … 10,000,000) | `tb_entry`, `VT[]` | read from the stock image; plain contiguous constants. Index > 35 / > 13 is refused (stock would read unrelated rodata) |
| 0x80013100 scaled product | `mulscaled` | disassembly; spot-checked against the stock helper |
| 0x800005D0 signed 64-bit divide | `sdiv` | zero divisor returns 0 in stock (verified in the model); reproduced and reported as `ACQ_DV_ERR_DIV0` so such a result is never used |
| key-255 refresh chain 0x8001D714 → 0x8001D71C → 0x800070F8 → tail | `acq_settings_refresh` | stock chain executed end-to-end in the model on 1500 random images; 0 mismatches; no direct FPGA write on this path |
| stock boot `fpga_cmd_init` (0x800155D4, reg1=1) | `app_init` | now issued first, as stock |

### Derivation (all arithmetic as stock: 32/64-bit wraps, magic-number /25 and /1000, IEEE single/double)
* time/div tb = table[s[0x14]] (ns) → s[0x18]. Vertical: for each channel, v = BD08[s[0x4A]/s[0x8C]], offset term `v*s[0x50|0x94]/25`, running sum clamped to ±127v/25, result `sum*25/v` (s[0x70], s[0xB0]); trigger pixel s16 s[0x48] = (CH-B value if s[0x40]!=0 && s[2]!=0 else CH-A) + 128, clamped 29..227.
* Constants by mode (mode==1): s[0x157]=1 and (32768, 30000, 10000, 12) when s[0x41]==1 && s[0xED]==0 && s[0xF9]==0, else s[0x157]=0 and (65536, 60000, 20000, 13) (RAM 0x8009E300..E30C).
* Sample rate D = s[0xD0] (mode != 0): clock word (0x8009E2FC, 250,000,000) when idx <= w20 (chB==1: <= w20-1); otherwise `1000*w12 / (tb*12/1e6)` (tb > 1 ms) or `(1000*w12 / (tb*12/1000))*1000`; halved when chB == 1. Mode 0 keeps the stored value.
* R = mulscaled(D, tb*12000): R < 15 → s[0xEF]=2 (+ "Limit" popup), R < 300 → 1, else 0; s[0xF4]=1 if R>=300 and (chB==0 ? R<=1500 : R<1200). Depths s[8]=w12 (>>1 if chB), s[0x10]=w8 (>>1 if chB); s[0xF0] ladder (15→200000, 24→125000, 30→100000, 60→50000, 75→40000, 120→25000, 150→20000, 240→12500, else 10000; 10000 when s[0xEF]==0). s[0xED]=1 when s[0xF7]==1 and tb >= 200 ms (mode != 0).
* Pre/post depth s[0xD8] = clamp(s[8]/2 + mulscaled(D, s64 s[0x20]), 0, s[8]), s[0xDC] = s[8]−s[0xD8]. Float multiplier s[0xE4]: 1.0 when s[0xEF]==1; else `(float)(Q1/2500.0)` (tb <= 100 µs) or `(float)(Q1/25.0)` (Q1 = mulscaled(D, tb*100000 | tb*1000)), or (float)s[8] when the count is small. Window s[0xE0] (ceil) and s[0xE2] (clamped 150..299) from two scaled terms divided by `(u64)f`; E0 ≤ E2 enforced; multiplier re-derived as `s[8]/(E2−E0+1)` when it exceeds it. s[0x30], s[0x38] and s[0x138] as in the source.

## 3. Stock ordering (now established)
Boot: SPI init → `fpga_cmd_init` (0x800155D4) → **0x80012EBC** (calls the loader 0x8001ADDC; if invalid, default init) → both end with `0x8001D714(255)` → key handler → **derivation** → (UI/FPGA side effects) → later link test (0x800156F8) → apply_config (0x8000F900, from the main-loop state machine 0x8001B314 at 0x8001B470/0x8001B4C4). So stock **recomputes** every derived field after loading; the R10 path that accepted stored values was wrong and is removed: `app_load_settings` always refreshes.

## 4. Do stock defaults now give a valid configuration?
Yes: defaults (mode 1, chB enabled, time/div index 16 = 200 µs/div) derive D = 12,500,000 Hz, depth 30,000, window 0..299, multiplier 100.0, trigger wrap 0x10000, reg-7 word from (250,000,000, 12,500,000, chB=1); the stock chain run on the same defaults agrees byte-for-byte except s[0xE8]/s[0xEA], which the native refresh also sets. Host test asserts these values.
Native app: `app_init` (reg1=1, link test) → `app_load_settings(NULL)` → RUN → first `app_step`: stock apply_config sequence, then the R9 capture cycle.

## 5. Not reconstructed / honest limits
* FPGA/UI side effects of the default init and refresh: `0x8000FCFC(10000,500)` (regs 0x10, 0x11), `0x8000FD68(1)` (reg 6 bit1), `0x8000F9B0` (reg 0x1A), `0x80008BA0`, `0x800095FC`/`0x80012624` (channel front-end), `0x80021AC0`. Unidentified registers: **not** written. Consequence: analog front-end state is whatever the FPGA powers up with; real captures may differ from stock until these are identified.
* Native flash read: stock = cmd 0x03 + 24-bit address on SPI0 (0x01C05000, PC0–PC3 mode 2, ready check 0x80020F00(60)); SPI0 init (0x8001CA38/0x8001CA88) not decoded. Not needed for defaults, so deferred; the app therefore ignores a valid flash image (user settings) today.
* Trigger state machine 0x8001B314 (decoded, not implemented): `s[0xEC]` 0 idle → (apply_config, timer 0x801EA494 sized from D) 1 → timer expiry: select timeout timer 0x801EA4AC (5000 / 200000 / 500000 units), start capture 0x8000F7D0 → 2: poll reg 0x0F bit0; on trigger store position (0x8000F660) to s[0x44], state 0, SINGLE (mode 2) → mode 0; no trigger: SINGLE waits, other modes force-trigger (reg1=0x80) on timeout; state 3: long-timebase (s[0xED]) path with timer 0x801EA4A0 and window rebuild. Open: software-timer units/objects (0x80003E0C/0x80001960), 0x8001BFE4, 0x8000FCD8, RAM 0x8009E330/E314, the exact names AUTO/NORMAL for s[0x41]. No trigger mode is implemented natively.
* RMS normalisation (0x80006AD8 post-loop, const 0x3F2) and calibrated measurements: not reconstructed. Display: raw 8-bit codes, plus a horizontal scale label (time/div from the recovered table, sample rate); no volts.

## 6. Build and results
`make STOCK_BODY=<body> all undef-app` (xPack GCC 14.2.1, `-Werror`; `v10_app` additionally links the toolchain's `libgcc.a` for soft-float helpers): `v10_app.bin` 22,680 B `cf49b493001c3d9a2f30a738b03f74c0aab88b6bc46cb701439b3b86185c5bad`; `v10_app.elf` `3dc0643fe29d78b4ee92a68f3a17a511ac29a89a8b408938ee5d11a5895bdee2`; no undefined symbols. `lcd_bringup.bin` 4,788 B `00fbd7c2…8cdb` unchanged; `g3_ext_full.bin` `09262f5b…` unchanged. Suites: hosttest, hosttest-r5, hosttest-r9 (two expectations updated for the new reg1=1 write), hosttest-g3, hosttest-r10 (R10 + R11 vectors: 16,505 + 5,535 checks) pass. Vectors: `tests/vectors/r11_vectors.txt` (regenerate with `tests/emu_diff_r11.py STOCK_BODY OUT`); ARM-code check `tests/emu_arm_derive.py out/v10_app.elf VECTORS`.

## 7. Physical validation required
Everything above is arithmetic/sequence equivalence in a CPU model. Needed on hardware: FPGA register effects of apply_config for these derived values, readiness/trigger bit meanings, sample integrity, front-end state without the unreconstructed side effects, timing of the bounded waits. Nothing has been flashed or executed on the instrument.

## 8. Next priorities
(1) implement the 0x8001B314 state machine once the timer object semantics are decoded; (2) identify regs 0x10/0x11/0x1A and the front-end routines; (3) SPI0 NOR read; (4) RMS normalisation and calibrated measurements; (5) joint plan / V9 archive (still not supplied).
