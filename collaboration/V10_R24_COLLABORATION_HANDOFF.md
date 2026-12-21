# V10-R24 collaboration handoff (private; branch `v10-r24`, from `v10-r23` `307a6c6`)

State: local branch, not pushed; frozen R8.1 baseline and earlier branches unchanged. NOT physically validated; local candidate image is NOT for installation.
Read first: `docs/V10_R24_REPORT.md` (results, matrix, blockers), `docs/V10_STOCK_FUNCTION_INVENTORY.md` ("R24 updates"), `reconstructed_firmware/maps/v10_function_register.json`.
New modules: `norm_src`, `freq_cnt`, `saved_rec` (read-only), PE11 `pwrkey` wired record-only. New host targets: `hosttest-r24-norm`, `hosttest-r24-freq`, `hosttest-r24-rec`.
Safety invariants (unchanged): no flash writes (SPI0 read-only; the stock saved-record index reset is NOT replicated), no GPIO/FPGA speculative writes, power latch never released, `V10_SHUTDOWN_ENABLE` off, `#KEY` denied, generator disabled by default.
Correction: R23's "no stock settling mechanism exists" is withdrawn; see report section 9 for wording and the physical characterization procedure.
Open items: report section 10 (each with exact blocker and next step).
