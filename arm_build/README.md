# arm_build — Track B build (R8.1 extension) and minimal V10 probe

Reference compiler: xPack GNU Arm Embedded GCC 14.2.1-1.1 (see `../BUILD_INSTRUCTIONS.md`).

| Command | Result |
|---|---|
| `make -C arm_build XPACK_DIR=...` (same as `make g3`) | Compiles and links the extension → `out/g3.elf`, `out/g3_ext_full.bin` (compiled **without** any stock firmware) |
| `make -C arm_build minimal XPACK_DIR=...` | Minimal V10 probe → `out/minimal.bin` (compile/link only; boot not demonstrated) |
| `make -C arm_build hosttest-g3` | Host tests (no ARM toolchain needed) |
| `make -C arm_build clean` | Removes `out/` |

Regenerating the patch payload/manifest or producing the modified application needs your own compatible stock V2.0.5-III body (see `../COMPATIBILITY.md`). Linker scripts: `ld/gen3_ext.ld` (extension region with overlap ASSERTs), `ld/v205_symbols.ld` (stock symbol addresses). Flags: `-mcpu=arm926ej-s -marm -mfloat-abi=soft -ffreestanding -fno-builtin -fno-common -ffunction-sections -fdata-sections -fno-stack-protector -Os -Wall -Wextra -Werror`; no libgcc is linked.
