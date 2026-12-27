# V10 (V2.0.5-III) stock-functionality inventory (R14)

Evidence only: string labels and code found in the 648,160-byte stock body. "Native" = in `v10_firmware`. Verification: **H** = executed-stock equivalence or arithmetic tests; none is physically validated. Nothing here assumes a feature exists beyond the evidence.

| Function | Stock evidence | Reconstruction | Native | Offline verification | Dependencies |
|---|---|---|---|---|---|
| Acquisition run/stop/trigger state machine | `0x8001B314` | R12 full | yes | H | physical timing |
| Single / normal / auto modes | labels `normal`, `Auto`, `Manual` (`0x8001C8D4..`); menu page `0x80019304` toggles s[0x40..0x43] | field→label mapping unresolved | RUN/STOP only | – | label table order |
| Trigger source CH1/CH2, slope Rise/Fall | labels `CH1`,`CH2`,`Rise`,`Fall` | mapping to s[0x40..0x43] unresolved | no | – | as above |
| Trigger level | s[0x48] derived (R11) | derivation only | no control | H (R11) | menu semantics |
| Timebase (36 entries 1 ns..500 s) | table `0x8002BBE8`, s[0x14] | R11 | yes (±1) | H | – |
| Voltage ranges (14, 500 µV..10 V/div) | table `0x8002BD08` | R11 | yes (±1) | H | – |
| Channel enable CH1/CH2, A+B | s[2] | R9/R12 | A / A+B | H | other s[2] values |
| Vertical position, coupling (`DC`/`AC` labels `0x8001C8AC`) | s[0x88]/[0xC8], s[0x74]/[0xB4] | R12 front end | yes (coupling bit shown as 0/1, AC/DC polarity unresolved) | H | – |
| Bandwidth limit `CH1_20M`/`CH2_20M` | labels `0x800187D4`; shift-word bits 13/22 via `0x800124E8` for s[1] 6..9 | partial | refused (gated) | – | modes 6..9 |
| Frequency meter / counter / inverted | labels `F_Meter:`,`Counter:`,`Inverted:` (`0x800187A0..`), `freq_hz timeout` | not reconstructed | no | – | separate mode |
| Measurements | labels `Frq`,`PKPK`,`Mea:`,`AMP`,`RMS`,`Duty`,`MAX`,`MIN`,`TOP`,`Bas`,`T+`,`T-`,`Dut-`; engines `0x80006AD4`, `0x800066C8`, `0x800061AC`, out structs `0x801F1230/0x801F1298` | loop of engine 1 only | independent nominal min/max/pp/avg/RMS/AC-RMS, period/duty (samples) | H (arithmetic) | stock tails (soft-float) |
| Cursor / math / FFT | no label found | – | no | – | – |
| Waveform storage / reference | `Can't save XY`, `save imgIdx`, `SAVE DONE` (`0x8001BA20..`) | not reconstructed | no | – | flash writes (forbidden) |
| Screenshot storage / viewer | `Image view`, `Stop=`, `Exit` (`0x80012E38`) | not reconstructed | no | – | flash |
| Signal generator | regs `0x10/0x11`, 256-entry table (R9 notes), `Vol=2.5V/3.0V` labels | provisional | no | – | FPGA regs unresolved |
| USB | `--usb connect--`, USBC/USBS (mass storage), main-loop `0x8000E72C` | not reconstructed | no | – | controller init, IRQ |
| Firmware upgrade | `Upgrade successful!/failed!`, `Please restart.` | not reconstructed (never to be) | no | – | – |
| System: overclock / normal clock | labels `0x80017E1C` | not reconstructed | no | – | – |
| Calibration (gain / DC offset / factory) | `Gain calib mode`, `Calib:AC gain`, `Calib:DC offset`, `Factory calib`; handlers `0x8001C1A0` (gain), `0x800080A8`, `0x80007F90` | loaders read-only (R13); handlers analysed | read-only load; auto/manual calibration NOT implemented (writes) | H (loader) | flash writes forbidden |
| Reset / defaults | `Reset`, `0x8001BBB0` (resets settings + cal) | analysed | defaults only in RAM | – | – |
| Power management / battery | `Vol=...` labels only | none | no | – | – |
| Key scanning / events | `0x80012698`, `0x80012764`, `0x80010DD0` | R14 full | yes | H (400 vectors) | beeper `0x80005F00` |
| Menu (six pages) | `0x80005588` + page handlers `0x80017E40`, `0x800188D8/0x800189AC`, `0x80019304`, `0x8001800C`, `0x80017CB4`, `0x80018B34` | navigation reconstructed; page contents not | independent 9-item menu | H (native logic) | page decoding |

Completeness note: of ~20 stock function groups, key scanning, acquisition control, timebase/range, front-end and read-only persistence are reconstructed natively; the rest are documented as above.


## R15 update (branch `v10-r15`)

Evidence tags: S stock, R reconstructed, H host-tested / Unicorn-equal, I inference. Nothing is physically validated.

| Group | Stock evidence | State (R15) |
|---|---|---|
| Main scope keys `0x80013520` | keys 0xF run/stop, 3 SINGLE (s[0]=2; needs s[1]==1, s[0xED]==0), 9 (toggles s[0x130], meaning unresolved), 5 channel select, long 5 (0x85) CH-B toggle | reconstructed + native (`ctl_main_key`), Unicorn-equal, 500 vectors |
| Trigger fields | s[0x40] source (0 CH1/1 CH2), s[0x41] sweep (1 normal/0 Auto), s[0x42] slope (0 Rise/1 Fall; this is the FPGA polarity bit R11 named `trig_en`), s[0x43] level mode (1 Manual/0 Auto); level code s[0x48] follows the source channel position | native toggles (src gated to s[2]==1); no separate level key exists in stock |
| Range / timebase / position keys | `0x80013A48`, `0x80014280`, `0x80013BA0`, limit `0x80010534` | transcribed natively; app test (not differential) |
| Horizontal position | no stock key writes s[0x20] (only resets) | INDEPENDENT native item (0.1 div steps, bound +-6000*tb ps) |
| Quick toggles `0x8001C48C` | couplings 0x4A/0x4F, probe 0x42/0x43, trigger 0x45/0xCE/0x4E/0x47, 0x49 auto setup | couplings and trigger toggles native; probe, AUTO setup (`0x80008430`), zoom (`0x8002239C`) NOT implemented |
| Measurement engines | `0x80006AD4` voltage stats, `0x800061AC` TOP/BASE, `0x800066C8` edge/period/frequency/duty; callers `0x80017710`, `0x800177F8`, `0x80017908`, `0x80017A18` etc. | reconstructed, Unicorn-equal (2100 vectors), linked into the app |
| Calibration | engine multiplies by per-mille gain s[0x7C]/s[0xBC] and divides by fixed 1010/970 | corrects R14: gain IS applied post-ADC in stock measurements |
| Sample timing | fetch `0x8000F7DC`: reg 0x16 = decimation-1; G14 = 25000*n/window (`0x80017634..`) = samples per division x 1000; T = runs*1e6*tb/(pairs*G14) ps | stock does derive time from fetch geometry (25 samples/div nominal), not from display columns; window geometry in the native app is INFERENCE |
| Roll ring fetch `0x8001331C`/`0x8001C42C` | not traced | unchanged: explicit `WF_ERR_ROLLSRC` |

## R16 additions: USB controller and device stack (stock evidence used by the native driver)
| Stock function / data | Role | Native status |
|---|---|---|
| `usb_set_mode` `0x8001FE88` (mode byte `0x8009E590`) | init order: CCU `0x800207D8`, PHY tuning `0x80004654`/`0x80020818`, SRAM map `0x80003F90`, ISCR `0x80004418/34/50/A4`, VEND0, masks/flags, IRQ 26 registration `0x80001894`, HSEN, INTRUSBE\|=0x27, INTRTXE\|=1, SOFTCONN | reconstructed as `usb_musb_init`/`usb_musb_connect` (IRQ registration deliberately not reproduced: polled) |
| ISR `0x800204A8`, EP0 handler `0x800201D8` | bus events, EP0 state machine, bulk RX dispatch | reconstructed as polled `usb_musb_poll` |
| TX/RX endpoint config `0x8001FC74`/`0x8001FCFC`, FIFO `0x80003FA8` | CSR/MAXP/FIFO programming | reconstructed (exact FIFO sizes; stock rounds to 512) |
| `0x8001CFA4`, `0x8001D00C` | SET_CONFIGURATION (EP1 only; EP2 never configured in stock), SET_ADDRESS (FADDR before status) | native: FADDR after status stage, EP2 configured (never sent on) |
| Stock CDC descriptors (RW image `0x8009E400..`) | VID 0x0483 / PID 0x5740 (ST's identifiers), 0x4B-byte configuration, bulk maxp fixed 0x200 | evidence only; native descriptors are new |
| Stock USB modal screen `0x8001FD7C`, `usb_set_mode` modes LIVE/MSC/CDC, MSC/FAT path | UI + mass storage | NOT reconstructed, not needed (`#MODE` is unsupported natively) |
| `0x80004278` status leaf | disassembles as constant result | not used (standard MUSB semantics instead) |

## R17 additions: signal generator, probe, zoom, AUTO, sample-window origin
Columns: SI stock identified, SR stock reconstructed (semantics decoded), N native implementation, V offline verification, P physical validation (none for every row), L limitations.
| Function (stock) | SI/SR | N | V | L |
|---|---|---|---|---|
| Generator set freq/duty `0x8000FCFC` | SI+SR: reg 0x10 = round(((f<<28)/125e6)/10), f in 0.1 Hz; reg 0x11 = (duty<<28)/1000 | `gen_freq_word`, `gen_duty_word`, `gen_set_freq_duty` | Unicorn word vectors, 30 cases, equal | FPGA meaning of reg 0x11 duty threshold unknown (U); reg 0x11 is also the boot link-test register |
| Generator enable/disable `0x8000FD68` | SI+SR: reg6 bit1 = output, disable loads an all-zero table | `gen_enable` / `gen_disable` (native enable order: table with output off, then freq/duty, then bit 1; stock sets bit 1 first) | register-order host test (whitelist regs 6/0x10/0x11) | no electrical data; fault latch is native |
| Table load `0x8000FDBC` | SI+SR: reg6 bit2 = table write mode (bit 1 cleared meanwhile), 256 halfword writes to reg 0x10, restore, then `0x8000FCFC` | `gen_table_load` | host test | |
| Table builder `0x80021AC0` | SI+SR: types 0 sine (constant 6.2832, not 2*pi), 1 square (high for i < floor(duty*256/1000)), 2 triangle, 3 saw, 4 half sine, 5 abs sine, 6 stock ROM table `0x8002F56A`, 7 noise, 0xFF zeros; amplitude token scaling (3010 ~10/11, 3000 x1, 2510 ~10/13, other ~13/15) | `gen_table_build`, types 0-5, 7 and 0xFF | 1500 Unicorn cases (types 0-5 x 50 duties x 5 tokens) bit-exact | type 6: ROM table is stock data, not shipped, natively UNSUPPORTED; type 7 uses a native PRNG (stock `rand` sequence not reproduced); other types refused |
| Generator key handler `0x80021584` | SI+SR: key 7 (menu) opens page, 6/8 cursor, 0x10/0x11 digit/unit/duty, 3 defaults, 0xB/4 waveform, 0xF enable toggle, 9 exit; limits 10 MHz sine / 2 MHz other, duty 10..990 | `app_gen_key` (`app_gen.c`), LCD status line, `#GEN?` read-only | host test | unit wrap upward inferred; stock key 7 / s[0x131] bit 2 replaced by `gen_page`; stock reset path also calls the flash-save routine `0x8001B708` (NOT reproduced) |
| Generator settings s[0xFA],s[0xFC],s[0x100],s[0x104],s[0x108] | SI+SR; stock defaults 0, 500, 10000, 2510, 0 | native defaults; enable forced 0 at init regardless of the flash blob | host test | amplitude token cycle handler `0x80018F38` (system menu) not reconstructed: native keeps token 2510 |
| Sample-window origin `0x8001747C` | SI+SR: window = s[0xE2]-s[0xE0]+1, x = f2u(window*s[0xE4]), decimation ceil(x/3000), count x/dec, G14 = 25000*count/window | already in `acq_plan` (R15) | R15 suites | closes the R15 inference for the standard fetch; `s[0xEF]==1` path uses a 300-column display buffer, G10=300, G14=25000 (display envelope, not raw ADC samples): NOT implemented |
| Probe attenuation | SI+SR: s[0x75] (CH1) / s[0xB5] (CH2) = 0/1/2 shown as "1X"/"10X"/"100X" (keys 0x42/0x43 cycle 0->1->2->0); formatter `0x8001A600` multiplies displayed voltage by 10 / 100 for field 1 / 2; software-only (no FPGA or front-end write found) | NOT integrated | none | ratios come from the stock strings; scaling of measurements/trigger level not yet traced end to end; remote metadata unchanged |
| Zoom `0x8002239C` (key 0x8D) | SI+SR: toggles s[0x145]; entry needs AUTO off (s[0xF9]=0), s[0x10D]=s[0x10E]=s[0x13B]=0 and a ring/timebase condition; saves and zeroes s[0x78]/s[0xB8] (measurement flags) in RAM `0x8009E318`, raises s[0x14] to at least 0x0C, s[0x144]=s[0x14]-3, clears s[0x148],s[0x14C],s[0x28..2F]; exit restores | NOT integrated | none | it changes acquisition parameters (timebase floor) and disables measurements; display-only zoom does not exist |
| AUTO setup `0x80008430` / `0x80008568` | SI, partial: state byte `0x8009E3A4`; saves s[0x40], s[0x43], forces trigger CH1 / manual level, 0x30D40 (3 MHz ticks) settle timers, reads min/max via `0x8000F3D8`/`0x8000F378`, picks timebase index 3..0x16 from table `0x8002BBE8` using a frequency estimate; second stage derives range and position from the range table `0x8002BD08`; key 0x49 toggles s[0xF9] | NOT implemented | none | termination/failure handling not fully traced |
| Roll ring fetch `0x8001331C`, `0x8001788C` | SI, partial: roll step period from s[0xF0] against table `0x8002BBC4`; partial window path at `0x8001788C` -> `0x800175F0` | unchanged (R12 state machine; explicit `WF_ERR_ROLLSRC`) | R12 suites | head/tail/wrap and channel sync not decoded |
| Front-end bits 14/15/17/23, modes s[1] 6..9 (bits 13/22) | no additional stock writer found | unchanged: refused | | stay refused |
| Keys | 0x42/0x43 probe CH1/CH2, 0x49 AUTO, 0x8D zoom, 7 generator page (menu), 9 exit page; main-page key 9 remains unidentified (s[0x130]) | only 7 and the page keys mapped | | 0x42/0x43/0x49/0x8D identified, not wired |

Scope of other stock categories (not assumed to exist): waveform storage, screenshot storage, reference waveforms, cursor measurements, math functions, system/reset menu (contains the amplitude "Vol" cycle `0x80018F38`), power/battery, calibration procedures, USB mass storage (stock USB mode, not reconstructed): all NOT investigated in R17 beyond the above; remaining stock functions for the next assignment: AUTO `0x80008430`/`0x80008568`, zoom `0x8002239C`, roll fetch, probe scaling end to end, amplitude cycle `0x80018F38`, `s[0xEF]==1` envelope path, front-end bits 14/15/23.

## R18 additions
SI stock identified, SR reconstructed (decoded), N native, V offline verification, P physical (none in any row).
| Function | SI/SR | N | V | Limitations |
|---|---|---|---|---|
| Probe attenuation s[0x75]/s[0xB5] | SI+SR: every consumer found is a display formatter (`0x8001A600` multiplies the shown value x10 / x100; packers `0x80013A48`, `0x80013F38`, readouts `0x8000A5C0`, `0x8001EFB0..0x8001F19C`); no use in the measurement engines, trigger word, FPGA or front-end writers; software-only | `CTL_A_PROBE/B_PROBE` (keys 0x42/0x43 as stock, `#PROBE A|B`), LCD vdiv and CH-A readouts shown probe-tip referred with a [10X]/[100X] tag, `#SET?` A_PROBE/B_PROBE; exported vdiv/samples stay ADC-referred (no double application) | build + existing suites | trigger-level readout and cursors: no stock consumer found, cursors not present; CH-B readouts not displayed natively |
| Battery sampling | SI+SR: LRADC data0 `0x01C2340C` & 0x3F, sampled by `0x80019E7C` each 1 s (timer 1,000,000 us); init `0x80014BC0` (not executed natively) | `power.c` `power_bar_from_raw`, `app_power_poll`, LCD `B..` item, `#STATUS` BAT/BATLOW/AUTOOFF | Unicorn stock `0x8001A044` for all 64 raw values equal | raw 0..32 = low-battery screen then power-off (immediate, no debounce on this path); path for s[0x141] != 0 (alternate mapping at `0x80019F0C`) not reconstructed; charging detection not found |
| Auto power-off | SI+SR: 900 ticks (0x384) of 1 s with s[0x10B] != 0 -> save settings, beep `0x80005F00(0x64)`, delay `0x8000A8DC(0x64)`, clear PE6 | state only (`autooff_due`), idle reset on key events (I) | state tests | not executed; settings save NOT reproduced |
| Power latch | SI: PE6 (PE_DAT bit 6 at `0x01C208A0`... port E base `0x01C20890`) configured output and set high by `0x8001A17C` at start; cleared at `0x8001A0E4` (low battery) and in the auto-off path | hook `power_hooks.release_latch` exists, NOT wired | none | settles the R-series note: PE6 is the power hold; physical release not tested; PE11 read `0x800097BC` is a key/power input (role of long-press shutdown not traced) |
| Watchdog | SI: `0x800047C4` enables WDOG (0x01C20CB4/0x01C20CB8), `0x800047F8` feeds (0x01C20CB0 |= 0x14AF) | native neither enables nor feeds | | if boot0 leaves the WDOG running the native app resets: R19 dependency |
| Generator type 6 | SI+SR | `tools/extract_gen_rom.py` (hash-pinned input) -> locally generated `gen_rom_table.c`, weak symbol; absent = unsupported | Unicorn equal for 5 amplitude tokens | table never distributed |
| Generator noise | `rand` `0x800001D0` Thumb, `% 255` | native LCG, NOT stock-equivalent | | |
| Stored images/waveforms | SI, partial: `0x8001B92C..0x8001BA0C`: slot index at flash `0x002F2000` (0x208 bytes, RAM copy `0x801F19F0`), slot data at `0x002F3000 + idx*0x800` (idx < 0xFA = 250), writer `0x80020BBC` (flash program, never used natively), messages "save imgIdx", "SAVE DONE", "Can't save XY"; settings at `0x002B0000` (`0x8001B708`) | NOT implemented | none | slot record layout and index format not decoded: no read-only browser |
| SD/MMC and USB mass storage | SI: strings `SD_info->diskSize`, `mmc%d` errors (`0x80019594`), "Copy firmware to udisk" (`0x8000E9C4`), "Reload fpga firmware" | none | | a stock SD host driver exists; scope not traced |
| Cursors, math, reference waveforms, language menu | no strings or handlers found by string scan of the body (not proof of absence) | none | | |
| Zoom, AUTO setup, roll ring fetch, `s[0xEF]==1` path, front-end bits 14/15/23, key 9 | unchanged from R17 | not implemented | | remaining for R19 |

## R19 additions (platform / boot)
| Stock | Native | Status |
|---|---|---|
| `0x80000000` startup | `targets/v10_app/start.S` | native; stacks/vectors deviate in detail |
| `0x80003254` CPU PLL | `plat_clock_init` | exact sequence (Unicorn) |
| `0x8001D5DC` MMU | `plat_mmu_table`, `plat_mmu_enable` | table exact; enable ARM-only |
| `0x800047C4` / `0x800047F8` watchdog | `plat_wdog_enable` / `plat_wdog_feed` | exact (enable: documented deviation) |
| `0x80014BC0` LRADC init | `plat_lradc_init` | exact |
| `0x8001A17C` / `0x8001D6F4` PE6 | `plat_latch_assert` / `plat_latch_release` | role U; order deviates |
| `0x80019E7C` / `0x8001A070` shutdown tails | `lifecycle.c` | ordering only, opt-in, no save |

## R20 updates
- `0x8002239C` zoom key handler (key 0x8D): reconstructed, Unicorn-equal, not wired. Second view `0x80022278/0x800222A0`, indicator `0x8002217C`: unreconstructed.
- `0x80008430` AUTO timebase stage: reconstructed, not wired. Dispatcher `0x800059xx-0x80005B5C`, `0x80008568`, `0x80008F6C`, `0x80008D90`: unreconstructed.
- `0x8001331C/0x8001C42C/0x8001058C/0x800064E0`: fast-timebase interpolation buffer producer (earlier "roll ring fetch" label was wrong).

## R21 updates
- `0x8001747C` worker, roll path: reconstructed natively (`acq_roll_fetch_plan`, `acq_session_roll_fetch`; plan Unicorn-equal, 400 vectors); engines and display already native. Stopped-roll re-run not reproduced (deviation).
- Main-loop timers `0x8009E864` (50 ms) / `0x8009E870` (200 ms, nested in the display pass): reconstructed in `app.c roll_service`.
- `0x8001331C/0x8001C42C/0x8001058C/0x800064E0`: independent fast-timebase (EF 1/2) path; not part of roll (derived roll settings always have EF=F4=0). Still unreconstructed.
- Frequency/duty timing reference: `sb+0x14 = count*25000/n` and `s[0x18]` (S); already used by the native engine call.

## R22 updates
- `0x8000577C` AUTO dispatcher, `0x80008568` / `0x80008F6C` vertical stages, `0x80008D90` CH-B timebase stage, `0x8001C0C4` / `0x8001C134`, `0x80019D7C` / `0x80019DEC`, `0x8000BF1C`: reconstructed in `auto_setup.c`, Unicorn-equal (3000 cases), wired through `app_auto_service`.
- `0x80008430` (R20) is now fed by the vertical mid value and used by the dispatcher. `0x80008910`, `0x80008A10..0x80008CB4`, `0x80008BA0` (front-end re-apply wrapper): not AUTO, unreconstructed.
- `0x8000F378` (reg 0x12 pair), `0x8000F3D8` (reg 0x14), `0x8000F39C` / `0x8000F3F0` (regs 0x18/0x19, separate frequency feature, caller `0x80010198`): read-only; first two native, last two unreconstructed.
- `0x8001001C` trigger-level helper (s[0x126]==3) consumes the AUTO monitor bytes `sb[0..1]`: unreconstructed, not AUTO.
- `0x80010DD0` key swallow + `s[0x142]` clear = AUTO hold exit (already in `kp_get_event`).
- `s[0x78]`/`s[0xB8]`: per-channel measurement-item enable masks; worker CH-B gate native for roll.

## R23 updates
- `0x8001331C` fast-timebase driver, `0x8001058C` trigger probe (STOP branch unmapped), `0x80010720` ef!=0 ring geometry, `0x80010964` alignment, `0x800064E0` polyphase resampler (tables A `0x8002C5C4` public linear, B `0x8002BFB6` local-only): reconstructed in `fast_interp.c`, Unicorn-equal (5692 checks).
- `0x80022278` zoom second-view builder, `0x8002239C` zoom handler (key `0x8D` = long-press of `0x0D`): native zoom with envelope and interpolation sources; `0x8001C42C` normal sample path, `0x8002217C` indicator, `[0x8009E314]`: unreconstructed.
- `0x8001A1E4` (previously labelled `0x8001A1F0`) = PE11 key state machine, 15 ms timer `0x80182904`: reconstructed in `pwrkey.c` (unwired). Not a front-end settling machine (R24 correction: this does not show that no settling is needed; see R24 report section 9).
- `0x800176B4` ef==1 worker branch: engines run on resampled buffers; top/base engine gated by `mask & 0x1808`; CH-B gated by `s[0x78]` (reason open).

## R24 updates
- `0x8001C42C` -> `0x80010720` (non-fast branch): reconstructed as `norm_src.c` (Unicorn-equal, 1500 cases); used for `s[0xEF]==0 && s[0xF4]==1` main view and zoom second view (`wf_src==4`). Count > 1536 refused.
- `0x8001058C` STOP branch: hysteresis centre `s[0x136]` (`0x801B20B8+0x36`), latched at RUN->STOP/SINGLE; "STOP" = SINGLE-completion / stop-while-armed path.
- `s[0xEF]==2` ("Limit", R < 15 samples per screen): `0x800121F4` returns without a display record; native shows no waveform + `LIMIT=1`. Unreachable on the nominal timebase table at nominal rate.
- `0x8000F3F0` frequency read-out (regs 0x0F bit3 busy, 0x18 counter, 0x19 timeCnt): reconstructed (`freq_cnt.c`), read-only poll, `#FREQ?`, UNIT=UNKNOWN. Caller `0x80010198` amplitude/timer gating not integrated.
- Saved records: index `0x2F2000` (u16 slot[250], cap, count), data `0x2F3000+slot*0x800`; layout in `saved_rec.h`; stock loader `0x8001BA7C` writes (resets) an invalid index (native never does), writer `0x8001B854`, reader `0x8001EC04`. Key dispatch for save/view not found.
- Item masks `s[0x78]/s[0xB8]`: reachable values 7 (0 in zoom) so the top/base engine `0x800061AC` is never reached in stock; native shows N/A in that case.
- `0x8001A1E4` PE11 machine integrated record-only; shutdown never executed.


## R25 classification (consolidation; not a completeness measure)
This table classifies the instrument functions investigated so far. It is **not** a percentage, **not** a claim of a complete stock replacement, and nothing is hardware validated.

| Class | Functions |
|---|---|
| Implemented and offline verified (against stock-equivalence vectors or format vectors) | measurement engines (R14/R15), timebase/range/coupling/trigger setting transactions and key machine (R14/R15), roll plan (R21), AUTO setup stage engine (R22), fast-timebase interpolation resampler (R23), normal-sample column plan (R24), frequency-counter derivation (R24), saved-record parser (R24), power-key machine (R23), settings/calibration read-only loading (R13) |
| Implemented with limitations | zoom (second view; indicator drawn as two edge lines, no pan key), fast-timebase STOP branch, Limit mode (no-waveform state; stale-record behaviour unproven), generator (local control; state during fault/reset undefined), USB CDC protocol (own protocol, VID/PID unresolved), battery/power-key reporting (request only) |
| Partially reconstructed | stock display layouts (functional, not pixel-identical), item mask computed-offset writers, retained-capture STOP-time redraw/zoom rebuild (stock re-read from the FPGA ring is not established) |
| Unsupported | persistent writes (settings, calibration, saved images), saved-record save/delete, saved-record local key navigation (stock dispatch not decoded), raw export of interpolated captures, remote AUTO/generator/key injection |
| Hardware-dependent (cannot be settled offline) | relay/gain/FPGA settling times, PE6 meaning, watchdog timeout, BROM entry state, measurement accuracy and calibration, frequency-counter unit/reference clock, USB enumeration, zoom pan keys and s[0x148] unit, physical key labels, key 9 in the main view (stock consumer of s[0x130] unidentified) |
| Intentionally disabled | physical shutdown (`V10_SHUTDOWN_ENABLE` off, latch never released), remote `#KEY`, remote generator activation, SPI0 write-class commands |
| Not yet investigated | stock calibration/service menus beyond those read, firmware-update paths, settings save, language/UI options not reached by the key map |

Known deviations from stock: no persistent settings save; saved records viewable only over USB; generator output disabled at start; AUTO is local only; native views are functional re-implementations; measurement values are nominal ADC-input-referred with unverified calibration; shutdown requests are recorded but not executed; the native main view does not act on key 9 (stock toggles `s[0x130]` under conditions; **correction of the R24 report row**, which stated that native key 9 toggles it).


## FW-DEV-01 update (branch `feature/fw-dev-01-functional-completeness`)

| Item | Result |
|---|---|
| `s[0x148]` zoom offset | consumer identified: derivation `0x800070F8` zoom pass (`X1 = tb*6000 + s[0x20] - s[0x148]`, ps) sets the ring start `s[0x30]`; zoom entry zeroes it; indicator `0x8002217C` reads it. Writer found by static read: key handler `0x800145B8` (logical keys 6/8; step `tbz*1000/10` ps, `/25` when `s[0x140]==1`; the same handler moves `s[0x20]` (RUN) / `s[0x28]` (STOP) when zoom is off); physical keys unresolved. Native: `zoom_pan` / `CTL_ZPAN` / `#ZPAN` (native control, RUN only). |
| Native fallback voltage readout | was referred to screen centre; now ground-referred like the stock engine (`meas_nominal_pos`). |
| Full matrix | `FW_DEV_01_COVERAGE_MATRIX.md` (supersedes the per-round tables for overview purposes; the tables above remain the evidence trail). |
