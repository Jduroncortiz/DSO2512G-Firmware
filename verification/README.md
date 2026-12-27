# Verification — frozen release vs development

| What | Script / workflow | Applies to | Inputs |
|---|---|---|---|
| **Frozen R8.1 verification** (checksums `SHA256SUMS`, bit-exact R8.1 builds, optional reproduction of the R8.1 patch) | `verification/verify_package.sh`, `.github/workflows/ci.yml` | `main` and tag `v10-developer-preview-r8.1` only | xPack GCC 14.2.1-1.1; optional stock application image |
| **Development verification** | `verification/verify_development.sh`, `.github/workflows/develop-ci.yml` | `develop`, `feature/**`, historical `v10-r*` checkpoints | xPack GCC 14.2.1-1.1; tier 4 only: your own stock body |

`SHA256SUMS` is a **historical R8.1 record**. On `develop` it is deliberately not regenerated: files changed by development legitimately differ from it (`sha256sum -c SHA256SUMS` reports changed files on `develop`; that is expected). A future release gets its own, new, separately named checksum list; the R8.1 list is never overwritten.

## Development tiers
1. **Source-only compilation** — Track B extension and the V10 targets compile and link (no undefined symbols, stack bound within budget). This tier also runs the **build-dependency regression** (`verification/test_build_deps.sh`: header edits, compiler-flag changes (Standard vs `-DV10_DIAG`) and LCD-table changes rebuild exactly what they must, and an incremental build equals a clean build) and the same kind of regression for the legacy Track B build (`verification/test_build_deps_arm.sh`: header, compiler-flag and linker-script changes; incremental == clean), and the **synthetic-build refusal checks**, which assert the exact policy exit status and message (`make_app_image.py` and the `make_eval_candidate.py` guard exit 3, `check_dist.py` exits 1 with `FORBIDDEN:` lines; exit 2 means an internal error and is a test failure, not a refusal). A *synthetic placeholder* LCD table replaces the stock-derived one (`v10_firmware/tools/make_stub_lcd_init.py`); images from this tier are **not equivalent to the real firmware** and must never be flashed or distributed.
2. **Host regression** — ASan/UBSan host tests. Tests that need the private stock body are reported **SKIPPED**, never passed; tests that use committed behavioural vectors (`v10_firmware/tests/vectors`) are skipped if those files are absent (regenerate locally with `tests/emu_diff_*.py` from your own stock body).
3. **Distribution verification** — `v10_firmware/tools/check_dist.py` (filename/hash/content policy of the tracked tree: stock-derived and binary-type names, synthetic-build markers, binary files embedding the synthetic-LCD sentinel, and **everything under `tests/vectors/` except `v10_firmware/tests/vectors/README.md`**; it is **not** a licensing or provenance review), the `release_checksums.py` self-test and Python syntax checks.
4. **Complete local build with private stock inputs** — `verification/verify_development.sh --xpack <dir> --stock-body <your body.bin> [--expect-app-sha256 <hex>]`. Generates the stock-derived tables locally (git-ignored), builds the real images, runs the stock-input host tests. **Never run in public CI.**
5. **Physical qualification** — not automated. See `docs/V10_NATIVE_EVALUATION_PLAN.md`; requires explicit Operator authorisation, backup and recovery qualification, controlled commissioning.

## Release-specific checksums
`SHA256SUMS` (R8.1) is frozen. For a future release, generate its own manifest from the exact tagged revision (not from a working tree, so line-ending settings cannot matter):

    python3 -I verification/release_checksums.py generate --rev <tag> --out <release-name>.sha256sums     # also writes <release-name>.sha256sums.sha256
    python3 -I verification/release_checksums.py verify --rev <tag> <release-name>.sha256sums            # or --dir <checked-out dir, core.autocrlf=false>

Outputs are created exclusively (`open(..., 'x')`): an existing manifest or companion file is never overwritten, a partial creation removes only what that invocation created, and concurrent invocations cannot interfere. Generation refuses an existing output, the reserved name `SHA256SUMS`, and any tree that violates the `check_dist.py` policy (so a synthetic image or a private vector cannot be sealed into a release). Publish the manifest and its `.sha256` as release assets; the manifest is not stored inside the tree it describes.

## What public CI records
`develop-ci.yml` runs tiers 1-3 and writes the list of passed and SKIPPED items to the run summary. Tier 2 vector-based tests are SKIPPED in public CI because the private vectors are absent; skipped is not passed.

Public CI never needs, downloads or produces proprietary firmware, flash dumps, generated stock-derived tables or evaluation candidates.
