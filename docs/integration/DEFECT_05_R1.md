# DEFECT-05: menu probe display and menu glyphs (corrective commit on 2ef22a2)

## Findings (source-verified)

1. **A PROBE / B PROBE showed `0NS`.** The menu `draw_menu` switch had no case for `CTL_A_PROBE` / `CTL_B_PROBE`, so they fell to `default`, which prints the H-offset word `s[0x20..0x27]/1000` as nanoseconds. The probe value itself was correct: `app_ctl_adjust` cycles `s[0x75]` / `s[0xB5]` 0 → 1 → 2 → 0 (`app.c`), and that value is what the DSP (`app_dsp_chan`, multiplier 10/100), the channel scale line (`ptag`, `[10X]`) and the USB probe field read.
   - **Classification:** formatting defect only. No change to the probe setting, measurement scaling or acquisition.
   - **Fix:** `probe_txt()` returns `1X`, `10X` or `100X`. The menu rows for A and B use it.
2. **The cursor `>` showed as `?`.** `gfx_glyph()` looks the character up in an order string that has no `>`, and falls back to `?`. The same was true for `*` ("H POS*", "Z PAN*") and for `[`, `]`, `~` and `%`, which are used in the probe tag, the approximate marker `~` in the FFT and frequency lines, and the scale line.
   - **Fix:** the six glyphs are appended at the end of the font table and order string. Existing indices (including `?`) are unchanged.

## Regression

`hosttest-r25-nav` (new checks): `probe_txt` outputs for 0/1/2; every character used by the view resolves to its own glyph, not the `?` fallback. On the original `gfx.c` the test fails with 6 characters falling back to `?`.

Not covered by a rendered test: the exact menu pixels. The probe text helper and the glyph table are tested directly. Screenshot confirmation by Antigravity is still required.

## Scope

No change to `app_dsp`, the measurement path, the acquisition path, the probe setting or any USB field.
