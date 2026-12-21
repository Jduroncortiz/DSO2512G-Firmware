# V10-R22 collaboration handoff — native AUTO setup (private, experimental, NOT physically validated)

**State**: branch `v10-r22` (from `v10-r21`), local only, never pushed. Full detail: `docs/V10_R22_REPORT.md`.

**What a collaborator can use**
* `v10_firmware/shared_f1c100s/src/auto_setup.c` + `include/auto_setup.h`: stock AUTO dispatcher and stages as hook-based pure logic; `tests/emu_diff_r22_auto.py` regenerates `tests/vectors/r22_auto.txt` from a local stock body (needs Unicorn; the stock binary is not in the repo).
* `app.c`: `app_auto_request/cancel/service` (bounded, non-blocking, transactional). Entry is local key event 0x0A (0x8A long press). No remote activation; `#AUTO?` is read-only.
* Findings: regs 0x12/0x14/0x18/0x19 are read-only in stock; 0x12 = (max,min) ADC bytes of the selected channel, 0x14 = frequency counter, 0x18/0x19 = unrelated period/frequency pair; `s[0x78]`/`s[0xB8]` = per-channel measurement-item enable masks, the stock roll worker skips CH-B when `s[0x78]==0` (now native).

**Needs hardware/Operator authorization (not done)**: identify the AUTO button, validate settling times and reg 0x12 behaviour, run AUTO on a real signal. **Do not** treat any AUTO result as validated.

**Boundaries kept**: no flash write, no full image, no bootloader change, no new modified-stock revision, generator stays disabled with remote activation denied, `#KEY` stays denied, SPI0 read-only, stock-derived tables local only.
