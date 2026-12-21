# V10-R18 report
Branch `v10-r18`, baseline `v10-r17` @ `7d3f2fa`. Experimental, NOT physically validated, no hardware access, flash read-only, nothing pushed.
## Completed (implemented + offline verified)
* Probe attenuation: stock consumers traced (display formatters only); native controls (keys 0x42/0x43, `#PROBE`), probe-tip referred LCD readouts with tags, `#SET?` A_PROBE/B_PROBE; exported vdiv and samples stay ADC-referred.
* Power/battery model: LRADC raw (6 bit) -> bar/low mapping reproduced from stock and Unicorn-equal for all 64 values (`tests/emu_diff_r18_power.py`, `hosttest-r18`); 1 s sampling, idle/auto-off state, LCD item, `#STATUS` BAT/BATLOW/AUTOOFF. Shutdown is NOT wired.
* Generator type 6 via `tools/extract_gen_rom.py` (hash-pinned local extraction, never distributed); Unicorn-equal; absent = unsupported. Noise remains an independent implementation (not stock-equivalent).
* Findings: PE6 is the power hold; watchdog handling; flash image/waveform slot layout; boot dependencies (see `docs/V10_STANDALONE_BOOT_DEPENDENCIES.md`).
## Not done (partial or unsupported)
Roll ring retrieval, AUTO setup, zoom, `s[0xEF]==1` path, front-end bits 14/15/23 and modes 6..9, key 9, saved-waveform browsing (index/record format not decoded), cursors/math/reference (no handlers found), SD/USB mass storage, shutdown execution. Documented in the inventory; none claimed.
## Verification / build
All prior host suites, `hosttest-r17`, `hosttest-r18` (73 checks), `arm_build` `hosttest-g3`, `make all undef-app` pass. Artifact hashes: see final message and `PROJECT_STATUS.md`. Frozen R8.1 artifacts unchanged; `main`, `v10-r13..r17`, R8.1 tag unchanged.
## Physical validation needed
LRADC scaling/thresholds, PE6 behaviour, battery bar, probe label behaviour, generator output, and all R17 items.
