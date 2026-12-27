# FW-DEV-03-R1: SDK and emulator handoff

## Source

- Branch: `feature/fw-dev-03-r1-integration-fixes`
- Base: `9519bd34a1fb32dd1e523419b0d5283b7499b1c1` (FW-DEV-03)
- Front-panel reference (accepted interim): `ec60470`, corrected at `2ded799`
- R1 source commit: **see bundle handoff** (filled by the bundle step; `git log -1` in the bundle)
- Bundle: `fw-dev-03-r1-integration-fixes.bundle` (cumulative, all commits on the branch from `9519bd34`)
- Bundle SHA-256: see `fw-dev-03-r1-integration-fixes.bundle.sha256`

Do not modify the reference checkout `checkouts\fw-dev-03`. Verify the bundle before use:
`git bundle verify fw-dev-03-r1-integration-fixes.bundle`

## Windows SDK build (pinned toolchain: xPack arm-none-eabi-gcc 14.2.1)

Run from `v10_firmware`. Each variant uses its own `OUT` directory, which rebuilds everything (the Makefile rebuilds on flag change).

Standard (requires the stock-derived inputs described in `BUILD_INSTRUCTIONS.md`):

    make OUT=out/standard STOCK_BODY=<path to stock_body.bin> all undef-app
    make OUT=out/standard stack-check

DIAG (same sources; adds verbose UART2 traces, control flow unchanged):

    make OUT=out/diag EXTRA_CFLAGS=-DV10_DIAG STOCK_BODY=<path to stock_body.bin> all undef-app
    make OUT=out/diag stack-check

Clean rebuild for each: delete the `OUT` directory first (in your own checkout only).

## Required results to return

| Item | Standard | DIAG |
|---|---|---|
| `v10_app` size (text, data, bss) | to fill | to fill |
| SHA-256 of `v10_app` binary | to fill | to fill |
| `stack-check` result (4 KiB SVC stack retained) | to fill | to fill |
| Linker ASSERT (image does not overlap exception/SVC stacks) | to fill | to fill |
| Warnings with `-Werror` | must be none | must be none |

Expected: the SVC stack is still 4096 bytes (`v10_app.ld` unchanged). The image size will increase slightly (new fields and the header helper). The increase must be reported, not assumed.

## Host verification run in R1 (Linux, not ARM)

| Suite | Result |
|---|---|
| `hosttest-dsp` | 572 checks, 0 failures |
| `hosttest-wfdiff` | 20000 cases, 0 mismatches, 0 failures |
| `hosttest-r21-app` | 63 checks, 0 failures |
| `hosttest-r22-app` | 30 checks, 0 failures |
| `hosttest-r25-nav` | 3677 checks, 0 failures (includes NAVAIL uniqueness and trigger-header geometry) |
| `hosttest-r16` | 7081 checks, 0 failures; R16 app glue 16 checks, 0 failures |
| Host `gcc -fsyntax-only -Wall -Wextra -Werror` on the changed firmware files (Standard and DIAG defines) | clean |

These are **host** results. They are not ARM build verification.

## Expected protocol changes (for the PC application)

See `FW_DEV_03_R1_PROTOCOL.md`. Key points: `WAV3 DT_PS` is `NA` for decimated captures; `TIMING` is status-driven; `BIN_MILLIHZ` / `PEAK_MILLIHZ` are new; `*_MHZ` names are legacy milli-Hz values.

## Emulator and integration notes

- Do not add emulator-specific workarounds. No change to the emulator was made in R1.
- Front-panel sequences: `docs/integration/FW_INT_01_FRONT_PANEL_REF_R1.md` (confirmed source behaviour, unresolved physical labels).
- The emulator capture reported `DT_PS = 800000` with LCD 12.5 MHz. In R1 this value is replaced by `DT_PS=NA` if `param > 1`. To confirm, report `DEC=` and `RATE_HZ=` from a `#WAV3` reply for that run.

## Requests for Antigravity

1. Screenshot the trigger header for the worst case: `SEL CH2 TRG CH2 Norm Fall Man` at 320 px; confirm nothing is cut at the right edge.
2. Report `#WAV3` `DEC=`, `RATE_HZ=`, `TIMING=`, `DT_PS=`, `DT_INF_PS=` for one capture.
3. Provide the DEFECT-02 description or a screenshot.

## Remaining unverified items

- ARM build, sizes, hashes and stack-check (SDK agent).
- Screenshot verification of the trigger header (Antigravity).
- Decimation of the observed capture (not established).
- Automated per-scenario DSP tests for B, C (two-tone) and the off-bin case.
- DEFECT-02: not located in the available material.
- Physical button labels for the front panel: unresolved.
