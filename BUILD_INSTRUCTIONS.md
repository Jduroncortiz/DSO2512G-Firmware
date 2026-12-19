# Build instructions

**DEVELOPER PREVIEW — NOT PHYSICALLY VALIDATED.** Building produces ELF/bin artifacts for inspection. None of them is a flash image and none is authorized for programming.

Everything below works from a clean extraction of this package; no file outside it is read except the toolchain (and, optionally, your own stock application).

## 1. Requirements

| Item | Version / note |
|---|---|
| Reference cross compiler | **xPack GNU Arm Embedded GCC 14.2.1-1.1** (`arm-none-eabi-gcc 14.2.1 20241119`) |
| Environment exercised | Linux x86-64, GNU make 4.x, host `cc` (GCC) with ASan/UBSan, Python 3.9+ (standard library only) |
| Not exercised | Windows (expected to work with MSYS2/xPack Windows Build Tools; **untested**), macOS, Clang/LLD (build files support `TOOLCHAIN=clang`; not re-verified here) |
| Not required | libgcc/compiler-rt (division helpers are in `v10_firmware/shared_f1c100s/src/aeabi_div.c`), Docker (optional `docker/Dockerfile` is provided), any proprietary file for building Track B; Track A needs the locally generated stock-derived LCD table |

Toolchain download: <https://github.com/xpack-dev-tools/arm-none-eabi-gcc-xpack/releases> (release v14.2.1-1.1, `xpack-arm-none-eabi-gcc-14.2.1-1.1-linux-x64.tar.gz`). The archive we used had SHA-256 `ed8c7d207a85d00da22b90cf80ab3b0b2c7600509afadf6b7149644e9d4790a6`; compare against the value on the release page yourself. Extract anywhere; nothing is installed globally.

Toolchain selection (`toolchain.mk`), highest precedence first: `TC=<prefix->`, `XPACK_DIR=<dir>` (default `$(HOME)/armtc/xpack-arm-none-eabi-gcc-14.2.1-1.1`), then `arm-none-eabi-*` on `PATH`. Check with `make -C arm_build check-toolchain XPACK_DIR=...`.

## 2. Build commands

```
X=/path/to/xpack-arm-none-eabi-gcc-14.2.1-1.1

# Track B — extension (flags: -Os -Wall -Wextra -Werror, ARM state, soft float)
make -C arm_build XPACK_DIR=$X            # default target = g3; needs NO stock input
# equivalent: make -C arm_build g3 XPACK_DIR=$X

# Track A — standalone bring-up target. The LCD init table is stock-derived and NOT distributed: generate it locally
# from your own compatible stock body (see v10_firmware/stock_derived/README.md). Without it, make stops with a clear message.
make -C v10_firmware XPACK_DIR=$X STOCK_BODY=/abs/path/stock_body.bin   # also: ... undef (fails on unresolved symbols)

# optional: minimal V10 probe target
make -C arm_build minimal XPACK_DIR=$X
```

| Output | Expected size | Expected SHA-256 (reference compiler) |
|---|---|---|
| `arm_build/out/g3.elf` | 17,728 B | `268e949ece60046d4672f24c9bc1bc53f0444363ba3269fc84e09a9dd3414c3a` |
| `arm_build/out/g3_ext_full.bin` | 7,168 B | `09262f5b4596deef39828116142973cd61d9f85332804d2c9095fcf0b61a5efc` |
| `v10_firmware/out/lcd_bringup.elf` | — | `c0a8e684771595565d55a85fd61a524ddf2b69826e01d8db9e292c47b92c381b` |
| `v10_firmware/out/lcd_bringup.bin` | 4,788 B | `00fbd7c28235eca747ee7d5a31c5c06ab5aced7a5c5bf98755ab753790f58cdb` |
| `arm_build/out/minimal.bin` | 343 B | `1a3b9e2e99f36df5834552715fe89c549f83e9833555db648ebdce73330886d5` |

`g3.size` should list .text 6568, .rodata 596, .data 4, .bss 13136. Hashes of compiler outputs are deterministic only with the reference compiler; a different compiler may legitimately differ.

## 3. Host tests (no ARM toolchain needed)

```
make -C arm_build hosttest-g3            # expect last line: ALL GEN3 HOST TESTS PASS
mkdir -p v10_firmware/out
make -C v10_firmware hosttest STOCK_BODY=/abs/path/stock_body.bin   # expect: ALL V10 HOST TESTS PASS
make -C v10_firmware hosttest-r5 STOCK_BODY=/abs/path/stock_body.bin # expect: ALL R5 HOST TESTS PASS
```
`hosttest-g3` compiles with a *test-only* key-allow mask; the ARM build keeps all remote keys denied. Warnings from the test sources (misleading indentation, one unused variable) are known and harmless.

## 4. Reproducing the frozen R8.1 extension

The extension **payload and manifest** are reproducible without any stock firmware:

```
python3 patcher/fwpatch.py -h      # tool help
```
To regenerate them you need your own pinned stock body (see `COMPATIBILITY.md`):

```
python3 patcher/mk_gen3_patch.py --body stock_body.bin \
   --elf arm_build/out/g3.elf --bin arm_build/out/g3_ext_full.bin \
   --nm $X/bin/arm-none-eabi-nm --out-dir out_patch
sha256sum out_patch/gen3_append.bin out_patch/gen3_v205III.manifest.json
#  ef810aaa0df8051290b44a92277433dd910f68de2d1306970ce63b30a939d21a  gen3_append.bin
#  79ed0d8e3f02042c9dfc334202cb1d1c3074d27746b2e3c18edb71cd3123e134  gen3_v205III.manifest.json
```
(`out_patch/_base_body.bin`, `_tmp_patched.bin` and `_tmp_report.json` are generator scratch files. They contain your stock code — do not publish them.)

To produce the modified **application image** from your own stock application image (header + body, 0x9E400 bytes) using the packaged manifest:

```
python3 patcher/fwpatch.py apply --base stock_app_image.bin --header-size 32 \
   --manifest manifests/r8_1/gen3_v205III.manifest.json --payload-dir manifests/r8_1 \
   --out app_r8_1.bin --report apply_report.json
sha256sum app_r8_1.bin
#  033aa815bafd6924f9a089df3c14e5eedb47b7460b867003c104add901219c9c   (658,592 bytes)
python3 patcher/verify_gen3_patch.py stock_app_image.bin manifests/r8_1/gen3_v205III.manifest.json manifests/r8_1   # expect: ALL PASS
python3 patcher/check_scatter_layout.py -h   # scatter/RW/ZI equivalence check (needs stock body and patched body)
```
`app_r8_1.bin` is a modified proprietary application: do not redistribute it, and do not program it as-is — it is an application region, not a flash image. `fwpatch` refuses unknown bases, already-patched inputs and in-place output.

## 5. One-shot verification

```
bash verification/verify_package.sh $X [stock_app_image.bin]
```
Runs: checksum manifest, the Track B builds (`g3`, default, `minimal`), expected-hash comparison, Track B host tests and — **only if a stock application image is supplied** — the Track A build and host tests (they need the locally generated LCD table) and the full payload/manifest/application reproduction. Every command's exit status is checked (pipelines cannot hide failures) and a test counts as passed only if its exit status is 0 **and** its success marker is present. Paths (toolchain, stock image) may be relative. Checks that need stock input but were not given it are listed as `SKIPPED`; the final line is `VERIFY: ALL OK (every check ran)`, `VERIFY: OK BUT INCOMPLETE …` (no failures, some skipped) or `VERIFY: FAILED …` (non-zero exit). Logs: `verification/logs/`.

## 6. Offline flash tools (optional; read `docs/HARDWARE_RECOVERY.md` first)

```
python3 tools/test_build_flash_image.py REFERENCE_LIKE_4MiB.bin APP_IMAGE.bin MANIFEST.json PAYLOAD_DIR   # needs a full 4 MiB flash image *you* supply
python3 tools/compare_flash_reads.py read1.bin read2.bin [read3.bin …] --report reads.json
```
These only read the files you pass. They need real flash images that this package does not contain, so their tests cannot run from the package alone.
