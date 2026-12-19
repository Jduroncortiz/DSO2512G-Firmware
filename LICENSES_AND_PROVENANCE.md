# Licences and provenance

**DEVELOPER PREVIEW — NOT PHYSICALLY VALIDATED.** This is an audit of what is in the package and on what basis. It is not legal advice.

## Licence status of this package's original work
**MIT**, copyright year 2026, applies to the original project contributions defined in `LICENSE_SCOPE.md` (`LICENSE`). The copyright notice is `Copyright (c) 2026 J. Durón Cortiz`. The source files carry no per-file licence headers; the root `LICENSE` governs. MIT never applies to stock firmware, stock-derived data or third-party material. This is not legal advice.

## Component audit

| Component (path) | Origin / author | Source location | Licence | Modifications in this project | Redistribution / attribution |
|---|---|---|---|---|---|
| Track A drivers and target (`v10_firmware/shared_f1c100s`, `boards/v10_pcb1011`, `targets`, `tests`) | Original project work; register behaviour matched to stock V2.0.5-III by disassembly | this package | MIT (original work) | — | Included. No code copied from XBoot, skysurf or H1BAN. Credit skysurf for independent cross-checks (R02 LCD events, R04 boot analysis). |
| `lcd_init_seq.c` (81 LCD events) — **NOT in the archive** | Generated locally by `v10_firmware/tools/extract_lcd_init.py` from the stock V2.0.5-III instructions (command/data/delay values; kinds 0/1/2; 80 bus events + 1 delay; routine at 0x80014EEC); the same event list was independently reported by skysurf R02 | derived from proprietary stock binary | **Not MIT.** Redistribution basis not established | — | Excluded; Track A therefore needs a locally generated copy from your own stock body (`v10_firmware/stock_derived/README.md`). The first Developer Preview shipped it provisionally; this package does not include it. |
| Linker/build (`arm_build/ld`, `Makefile`, `toolchain.mk`, `docker/Dockerfile`) | Original | this package | MIT (original work) | — | Included. xPack GCC is **not** redistributed (download link + SHA-256 only). |
| Track B extension (`reconstructed_firmware/gen3_pcb1011`) | Original; stock addresses/offsets are facts from our analysis; some function names follow H1BAN's naming for compatibility | this package | MIT (original work) | — | Included. No H1BAN code. |
| Extension payload and manifest (`manifests/r8_1/gen3_append.bin`, `gen3_v205III.manifest.json`) | Compiled from the original extension source; manifest holds addresses plus 4-byte expected/new words of stock instructions at patch sites (needed to verify the base) | this package | MIT (original work) | — | Included. Payload is our compiled code only; it contains no stock firmware bytes beyond the minimal expected-word checks in the manifest. |
| Patcher and offline tools (`patcher/`, `tools/`) | Original (Python standard library) | this package | MIT (original work) | — | Included. They accept only hash-pinned inputs. |
| Maps (`reconstructed_firmware/maps`) | Original analysis; names partly aligned with H1BAN's upstream naming | this package | MIT (original work) | — | Included. Addresses and our notes only. |
| Legacy V9B4 command-parser reimplementation (first preview: `reconstructed_firmware/shared/`, `gen2_pcb915_mod_v9b4/`, V9B4 maps/notes, `mod_ext.ld`, `v9b4_symbols.ld`) | Third-party MOD V9B4 derived behaviour | — | MOD authors' licence not established | — | **Removed.** Independently developed V9/V10 comparative findings remain in the analysis documents. |
| `docs/history/*.md`, `docs/recovery/*.md`, `docs/single_investigation/*` | Original documentation; credits to H1BAN (function map, structure names), skysurf (SINGLE hypothesis, offline R-series analysis) | this package | MIT (original work) | Redacted: per-unit lock-block bytes and read checksums removed | Included. Cites third-party material by name/hash only. |
| `v10_firmware/boards/v9_pcb915_reference/README.md` | Our note referencing skysurf R02 pin facts | this package | n/a (text of ours) | — | No R02 code or text copied. |
| `licenses/XBOOT_REUSE.md` | Our review record of XBoot (Jianjun Jiang, MIT), nminaylov/F1C100s_projects (GPL-3.0), minilogic/f1c_nonos (no licence) | reference only | — | — | **Nothing from those projects was copied.** If XBoot code is ever added, its MIT notice must be kept. |

## Upstream credits and public references
Only references that could be verified are linked; none is invented, and no copyright-holder detail is asserted.
* **H1BAN** — reverse-engineering package (decompiled firmware, function map, reconstructions). Not redistributed; follow his terms. No reliable public URL was found while preparing this package — **operator to supply** one if desired.
* **skysurf** — DSO_V914_offline R02–R12 (LCD GPIO/PWM/power findings, V9 acquisition, SINGLE-acquisition hypothesis). R02–R04 carry no licence: **evidence only, nothing copied**. No reliable public URL found — operator to supply.
* **Tim Schuerewegen** — DSO2512G firmware decompilation/modification work and fonts, discussed in the public EEVblog thread: <https://eevblog.com/forum/testgear/new-2ch-pocket-dsosg-sigpeak-dso2512g/> (thread listing; his posts around Oct 2023).
* **fpv191** and the MOD V8/V9x authors — earlier firmware/tooling lineage and donor image context (no verified public reference).
* Related community work, not used by this package: taligentx/zeetweak, <https://github.com/taligentx/zeetweak> (tweaks and fixes for Zeeweii oscilloscopes; it credits Tim Schuerewegen for fonts).
* Allwinner, Winbond and GCC/xPack names are used descriptively.

## Excluded from the public package (details in `DEVELOPER_PREVIEW_CONTENTS_AND_EXCLUSIONS.md`)
Stock and MOD firmware images, the modified application image, the supplied decompilation packages, instrument flash backups/reconstructions, lock/UID/calibration data, third-party PC applications, derived cross-version tables built from third-party binaries, private logs, and anything revealing personal paths or hardware identifiers.

## Notes for the publisher
1. The stock-derived LCD init table is permanently excluded; the local generation mechanism is retained.
2. No permission is claimed from H1BAN or skysurf beyond credit; nothing of theirs is included. Public links for them were not found and are not required.
3. Verify with `sha256sum -c SHA256SUMS` and `verification/verify_package.sh`.
