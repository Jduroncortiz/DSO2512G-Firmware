# V10-R17 report: acquisition tracing and native signal generator

Branch `v10-r17`, baseline `v10-r16` @ `0789719`. Experimental, private, NOT physically validated. No modified-stock revision, no hardware access, flash read-only.

## Delivered
| Item | Status |
|---|---|
| Native signal generator (`gen.c/.h`, `app_gen.c`) | implemented, local controls only, disabled at init (enable forced to 0, no startup register writes) |
| Generator read-only USB status `#GEN?` (any `#GEN` write form is `#ERR,DENIED`) | implemented; no remote activation exists |
| LCD generator status line | implemented |
| Sample-window timing origin | resolved from stock (see Timing) |
| Roll ring fetch, front-end bits 14/15/17/23, modes s[1] 6..9 | investigated, no new evidence: unchanged, explicit refusals |
| Probe attenuation, zoom, AUTO setup | decoded in part from stock; NOT integrated (no invented behaviour) |

## Timing semantics (S)
Stock refresh `0x8001747C`: window = s[0xE2]-s[0xE0]+1; x = f2u(window * float s[0xE4]); decimation = ceil(x/3000) (reg 0x16 = decimation-1); count = x/decimation; G14 = 25000*count/window. This is the R15 formula, now confirmed by evidence. With s[0xEF]==1 stock does not fetch: it uses a 300-column display buffer with G14 = 25000; those are uniform display columns, not raw ADC samples, and native does not use that path. Nominal/unverified timing indicators remain.

## Generator (S evidence, R reconstruction)
reg 0x10 = round(((f<<28)/125 MHz)/10) with f in 0.1 Hz; reg 0x11 = (duty permille << 28)/1000; reg6 bit1 = output enable, bit2 = table write mode; 256 halfwords written to reg 0x10. Types: sine, square, triangle, sawtooth, half sine, |sine|, noise; type 6 (stock ROM table) is unsupported natively because the table is stock data and is not shipped. Amplitude tokens 2510 (default), 3010, 3000, 2500, 1 scale the table; their electrical meaning ("Vol 2.5V/3.0V" strings) is inferred. Limits: sine up to 10 MHz, others 2 MHz, duty 10..990. Native safety deviations: output stays off while the table is written; hardware errors latch a fault that blocks enable; enabling needs RUN phase and an idle session; parameter edits while disabled touch RAM only. Reg 0x11 is also the boot link self-test register.

Keys (menu open): 7 opens the page; then 6/8 cursor, 0x10/0x11 digit/unit/duty, 3 defaults, 0xB/4 waveform, 0xF enable toggle, 9 exit.

## Verification (offline)
Unicorn: table builder bit-exact in 1500 cases (types 0-5, 50 duties, 5 tokens); freq/duty words 30 cases (`tests/emu_diff_r17_gen.py` -> `tests/vectors/r17_gen.txt`). Host: `hosttest-r17` 679 checks, register-order whitelist and fault gating; `hosttest-r16` app glue 16 checks. All earlier suites, `arm_build` `hosttest-g3`, and `make all undef-app` ("no undefined symbols") pass. No simulated instrument or generator output was used.

## Build
`v10_app.bin` 66,980 B, SHA-256 `51e8e0fd725d752bee501f1bd499abd4ec626f69062366c5b7e0aaf570b123dc`; `lcd_bringup.bin` unchanged (`00fbd7c28235eca747ee7d5a31c5c06ab5aced7a5c5bf98755ab753790f58cdb`).

## Remaining / hardware requirements
Roll ring head/tail/wrap and channel sync; probe scaling end to end (display multiplier x1/x10/x100 from s[0x75]/s[0xB5] is the only evidence); AUTO `0x80008430`/`0x80008568` termination and failure paths; zoom `0x8002239C` (changes the timebase floor and disables measurements, so it is not display-only); amplitude cycle `0x80018F38`; front-end bits 14/15/23. Physical output activation, amplitude, frequency accuracy, load and fault behaviour need separate hardware authorization. VID/PID 0x0483:0x5740 remains ST's and unresolved; no community PC app compatibility is claimed.
