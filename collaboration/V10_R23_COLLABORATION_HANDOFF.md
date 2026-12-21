# V10-R23 collaboration handoff (private, experimental, NOT physically validated)
Branch `v10-r23` (from `v10-r22` `13dda66`), not pushed. Full detail: `docs/V10_R23_REPORT.md`.
* New: `fast_interp.[ch]` (stock fast-timebase resampler/driver, Unicorn-equal), `pwrkey.[ch]` (PE11 key machine, unwired), native zoom + second view, item-mask gating, USB `#WAV2,2`, `INTERPRAW`, `BASIS=RESAMPLED`.
* Correction to R14–R22 notes: `0x8001A1F0`/timer `0x80182904` is the PE11 power-key machine, not front-end settling. No stock settling state machine found.
* Local-only: run `tools/extract_interp_tab.py` with the local stock body to build table B (git-ignored). Without it the interpolation path fails closed.
* Tests: `make hosttest-r23-interp hosttest-r23-app hosttest-r23-pwrkey` plus all earlier suites. Vector files are generated locally and never committed.
* Open items: report section 10. R24 candidates: report section 11.
* Constraints unchanged: no hardware access, no flashing, no pushes, no donor lock/calibration data, SPI0 read-only, `#KEY` denied by default.
