# V10-R10 report — native timebase, settings and acquisition configuration path

Status: **implementation + offline verification only. NOT hardware validated. No physical acquisition has been performed or claimed.**
Track A (`v10_firmware/`). The frozen R8.1 candidate and `main`/tag `v10-developer-preview-r8.1` are untouched.

## 1. Baseline
Branch `v10-r10` created from `v10-r9` (commit `0a0a2dd4bed1a315ab3ab9552f8e5450e61a2023`, which was created from `main` `6461034d9afceafb8fc42f59b1dc17935229bb5f`). R10 commit id: see the repository (`git log v10-r10`). Not pushed.

## 2. Collaboration inputs
`DSO2512G_JOINT_DEVELOPMENT_PLAN.md` and any skysurf V9.14 repo/archive newer than R04 were searched for again and are **not accessible** (locations in `collaboration/J00_BASELINE.md`, "R10 correction"). The V9 revision remains unidentified; J00 files were corrected to say so and were NOT aligned to the plan.

## 3. New functionality
| Stock routine | Native | Evidence |
|---|---|---|
| `0x8000FA28` fpga_timebase | `acq_timebase_word/apply` | S disassembly, R; ARM-model differential, 1500 vectors, every branch, 0 mismatches |
| `0x8001ADDC` settings loader | `acq_settings_load` | S, R; 200 vectors, 0 mismatches |
| `0x80012EBC` default settings init | `acq_settings_defaults` (+ `acq_settings_tab.inc`) | constants traced from the stock routine; 30 vectors, 0 mismatches |
| `0x8000F900` apply_config | `acq_apply_config` | write sequence reg2, reg7, reg5, reg0x0E, reg0x08, reg1=2, reg1=4; 400 vectors, 0 mismatches |
| app | `app_load_settings`, one-time apply_config before the first capture | host test |

### Timebase (reg 7)
No arguments. W = RAM word `0x8009E2FC` (initial 250,000,000, from the decompressed RW image), D = low 32 bits of s[0xD0], chB = s[2]. chB==0: r=W/D, q=10W/D (32-bit wrap); chB==1: r=(W>>1)/D, q=(10W>>1)/D; any other chB gives word 0. Words: r==1 → 0; q==25, r==2/5/25 and odd r have flag bits 22–27 as in `acq_timebase.c`; even r: 25000/25001 → `0x13FFFF+(r>>2)`, r<=10001 → `(r>>1)-1`, else `r/2000+0x180000`; chB==1: q==25, r<=5000 → `r-1`, else `r/1000+0x180000`. The flag bits are OR-ed over the low field exactly as stock (overlap included). The physical meaning of W and D (sample clock/rate, Hz) is an inference (I); the arithmetic is S. D==0 is refused before any write (stock divides by zero; behaviour not reconstructed, U).

### Settings
Loader: 345-byte flash read at `0x2B0000`, valid iff byte 344 == 99; 344 bytes copied; s[0],s[1]=1; s[0x20..0x2F]=0; s[266] outside 5..99 → 50; listed bytes cleared, s[301]=255; s[124]/s[188] outside 900..1100 → 1000. Defaults: 56 fixed stores. Observed on the user's recovered dumps (offline, not published): 1.bin–3.bin hold a valid blob at 0x2B0000, 4–8.bin are erased (defaults path). The flash read itself is **not** implemented natively (read-only transport left to the caller; no flash write/migration/calibration code exists).

### App
`app_load_settings(blob|NULL, clk_w)` → image → timebase check → `acq_session_set_cfg`. RUN only if rate_d != 0 and the float path is exactly reconstructible. With stock defaults only, s[0xD0]=0 and s[0xE4]=0, so the app **stays in NO_CONFIG with `cfg_reason` set** (a host test asserts this and that no hardware write occurs). With a valid flash image the first `app_step` issues the stock apply_config sequence once, then the R9 capture cycle.

## 4. Build and results
`make STOCK_BODY=<body> all undef-app` (xPack GCC 14.2.1, `-Werror`): `v10_app.bin` 12,260 B `490d07dcc6fec68323c4f05e2844f9f343eb45840876b9a62b221129e38545b5`; `v10_app.elf` 22,484 B `5a7c26a5b06a213345927964f5b347fe71586d9b0c3476539549477029b4c94f`; text 12,260, bss 6,180; no undefined symbols. `lcd_bringup.bin` 4,788 B `00fbd7c2…8cdb` unchanged; `g3_ext_full.bin` `09262f5b…` unchanged. Suites: hosttest, hosttest-r5, hosttest-r9, hosttest-g3 pass; `hosttest-r10` 5,541 checks, 0 failures. Vectors: `tests/vectors/r10_vectors.txt` (regenerate with `tests/emu_diff_r10.py STOCK_BODY OUT`, needs the user's stock body, SHA-checked).

## 5. Remaining stock dependencies / blockers (precise)
1. **`scope_update_timebase_params` 0x8000745C** (partly read, 0x8000745C–0x80007B00): derives s[0xD0] (rate), s[8], s[0xC], s[0x10] (ring size), s[0xF0], s[0xEF], pre/post depth (calls the 64-bit/float helper 0x80013100), s[0xE4]-type float; uses s[0x14] (timebase index), s[0x18]/s[0x1C] (64-bit time/div) and RAM base 0x8009E2F8 (+8 wrap, +12, +16, +20 written at 0x80007334–0x80007378: 0x10000/60000/20000/13 or 0x8000/30000/10000/12 depending on s[0x41],s[0xED],s[0xF9]). Not finished; **the table at pool 0x80007424/0x80007440 and the producer of s[0x18]/s[0x1C] from s[0x14] are not located.** Without it the app cannot derive rate/depths from defaults. A flash image stores s[0xD0] etc., but whether stock recomputes them before capture (it is expected to) is not proven, so the app takes them from the image only as supplied and marks `rate_from_image`.
2. Flash read transport (SPI flash, cmd 0x03 via 0x80020C50) not in the native tree.
3. Trigger state machine (main loop 0x8001B3B8–0x8001B6xx, s[0xEC]/s[0xE9]/s[0xEA]) and the RMS normalisation (post-loop of 0x80006AD8, const 0x3F2 at 0x800070D4) — not reconstructed in R10; no implementation without evidence.
4. Side effects of the default init (0x80019C18, 0x8001D710, 0x80021AC0, 0x8000FCFC(s[256],s[252]), 0x8000FD68(s[250]), 0x8001B708(0x2B0000)) not reproduced.
5. FPGA status bit meanings, poll bounds (DEV), buffer completeness/freshness criteria remain inferences; the stock main sample path issues no wait.

## 6. Acquisition-path readiness
Implemented (offline): init → settings image (flash blob or stock defaults) → timebase word → apply_config → arm → bounded status poll → sample read → validity flag → raw min/max/sum. Verified: arithmetic/sequence equivalence of the pieces with stock in an ARM CPU model. **Not** verified: any behaviour with a real FPGA or instrument, calibrated measurements, trigger modes, timing.

## 7. Next priorities
(1) Finish 0x8000745C and locate the s[0x14]→s[0x18] table; (2) native read-only flash read for the settings blob under explicit authorization; (3) main-loop trigger state machine; (4) post-loop RMS normalisation; (5) obtain the joint plan and V9 archive.
