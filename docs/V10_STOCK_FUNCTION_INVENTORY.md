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
