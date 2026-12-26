# Verification — frozen release vs development

| What | Script / workflow | Applies to | Inputs |
|---|---|---|---|
| **Frozen R8.1 verification** (checksums `SHA256SUMS`, bit-exact R8.1 builds, optional reproduction of the R8.1 patch) | `verification/verify_package.sh`, `.github/workflows/ci.yml` | `main` and tag `v10-developer-preview-r8.1` only | xPack GCC 14.2.1-1.1; optional stock application image |
| **Development verification** | `verification/verify_development.sh`, `.github/workflows/develop-ci.yml` | `develop`, `feature/**`, historical `v10-r*` checkpoints | xPack GCC 14.2.1-1.1; tier 4 only: your own stock body |

`SHA256SUMS` is a **historical R8.1 record**. On `develop` it is deliberately not regenerated: files changed by development legitimately differ from it (`sha256sum -c SHA256SUMS` reports changed files on `develop`; that is expected). A future release gets its own, new, separately named checksum list; the R8.1 list is never overwritten.

## Development tiers
1. **Source-only compilation** — Track B extension and the V10 targets compile and link (no undefined symbols, stack bound within budget). A *synthetic placeholder* LCD table replaces the stock-derived one (`v10_firmware/tools/make_stub_lcd_init.py`); images from this tier are **not equivalent to the real firmware** and must never be flashed or distributed.
2. **Host regression** — ASan/UBSan host tests. Tests that need the private stock body are reported **SKIPPED**, never passed; tests that use committed behavioural vectors (`v10_firmware/tests/vectors`) are skipped if those files are absent (regenerate locally with `tests/emu_diff_*.py` from your own stock body).
3. **Distribution verification** — `v10_firmware/tools/check_dist.py` (filename/hash policy of the tracked tree: it is **not** a licensing or provenance review) and Python syntax checks.
4. **Complete local build with private stock inputs** — `verification/verify_development.sh --xpack <dir> --stock-body <your body.bin> [--expect-app-sha256 <hex>]`. Generates the stock-derived tables locally (git-ignored), builds the real images, runs the stock-input host tests. **Never run in public CI.**
5. **Physical qualification** — not automated. See `docs/V10_NATIVE_EVALUATION_PLAN.md`; requires explicit Operator authorisation, backup and recovery qualification, controlled commissioning.

Public CI never needs, downloads or produces proprietary firmware, flash dumps, generated stock-derived tables or evaluation candidates.
