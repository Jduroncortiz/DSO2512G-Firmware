# Licence scope

**Licence: MIT**, for the original project contributions listed below only, copyright year 2026. The copyright notice in `LICENSE` is `Copyright (c) 2026 J. Durón Cortiz`; this package asserts no authorship or licensing authority beyond that notice. This is not legal advice.

## Covered by MIT (original project contributions)
* Track A sources: `v10_firmware/` (drivers, boards, targets, tests, tools), `arm_build/minimal_v10/`.
* Track B sources: `reconstructed_firmware/gen3_pcb1011/`, `arm_build/` (Makefile, linker scripts, README), `toolchain.mk`, `docker/`.
* Tools: `patcher/`, `tools/`, `reconstructed_firmware/tools/`, `verification/`, `examples/`.
* Original documentation and the project-authored maps under `reconstructed_firmware/maps/`, `docs/` (original text only).
* The compiled extension payload `manifests/r8_1/gen3_append.bin` and the manifest, as compiled output of the above (the manifest also quotes single 4-byte words of stock instructions at patch sites; those words remain third-party).

## NOT covered by MIT
* Proprietary stock firmware of any version, and anything extracted from it. None is distributed.
* **The LCD init table `lcd_init_seq.c`**: stock-derived functional initialisation data. It is **not in this archive**; each developer generates it locally (`v10_firmware/stock_derived/README.md`). The extraction *tool* is original and falls under the MIT scope above; its *output* does not.
* Third-party contributions: H1BAN, skysurf (R02–R12, no licence: evidence only, nothing copied), Tim Schuerewegen, fpv191, MOD authors, XBoot and other projects reviewed in `licenses/XBOOT_REUSE.md`. This project does not assign licences on behalf of other contributors.
* Toolchains (xPack GCC, Python, make) — referenced by link and SHA-256 only.
* Contributions from others without established redistribution rights.
