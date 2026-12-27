# V10 native firmware USB CDC protocol reference (V10-R25; PROTO=2; EXPERIMENTAL, NOT hardware validated)

Authoritative for the native application only (`#VER` answers `#OK,V10-NATIVE R25 PROTO=2 EXPERIMENTAL`, deliberately different from the modified-stock string). Source of truth: `v10_firmware/shared_f1c100s/src/dso_proto.c`, `targets/v10_app/app_usb.c`; offline-verified by `hosttest-r16` (7078 checks) and the app tests. The USB device uses VID/PID `0x0483:0x5740`, which belongs to ST Microelectronics and is **not owned by this project; the distribution restriction on this identifier is unresolved and unchanged**. Compatibility with community PC applications is **not claimed** (no evidence). No hardware enumeration has been attempted.

## 1. Transport and syntax
CDC-ACM serial, ASCII, one command per line terminated by `\n` (a preceding `\r` is accepted); command names are case-insensitive; arguments are comma-separated; unknown commands answer `#ERR`. Every reply is one line starting `#OK` or `#ERR`. Waveform replies are streamed and may be several kB; a reply in progress is dropped (and its snapshot released) if the link drops. Remote commands are processed from the main loop (bounded work per poll); a USB failure never stops local operation (the main loop keeps acquiring and drawing).

## 2. Query commands (read-only)
| Command | Reply | Notes |
|---|---|---|
| `#VER` | `#OK,V10-NATIVE R25 PROTO=2 EXPERIMENTAL` | identification |
| `#CAPS` | `#OK,CAPS,PROTO=2,FW=V10-NATIVE-R25,CMDS=…,WAV3=1,WAV2=1,ROLL=WAV2\|MEAS,ROLLRAW=0,ENC=U8OFF128,MAXCNT=3000,ZOOM2=WAV2:2,INTERPRAW=0,FREQ=RAW-READONLY,REC=READONLY,GEN=STATUS-ONLY,DENIED=KEY\|GEN\|AUTO,UNSUPPORTED=MODE\|MEM\|FLASH\|FPGA\|CAL\|RAWROLL` | capabilities |
| `#STATUS` | `#OK,STATUS,PHASE=RUN\|FAULT\|NOCONFIG\|BOOT,RUN=,FE=,ERR=,FRAMES=,FAULTS=,SNAP=,FROZEN=,ROLL=,LINK=,BAT=,BATLOW=,AUTOOFF=[,INTERP=1][,LIMIT=1],BOOT=,KEYLAST=,PWRKEY_SHORT=,PWRKEY_LONG=,SHUTDOWN_REQ=,SHUTDOWN_EXEC=0[,ZOOM=1,ZTB=]` | `RUN` 1 run / 0 stop / 2 single; `FE` front end applied; `ERR` last error code; `FRAMES` completed captures; `BOOT` = startup milestone bitmask (section 6); `KEYLAST` = last decoded key event code; `SHUTDOWN_REQ` = power key long press seen (request only, never executed: `SHUTDOWN_EXEC=0`) |
| `#SET?` | `#OK,SET,PHASE=,RUN=,MODE=,CHMODE=,SEL=,TBIDX=,TB_NS=,A_VIDX=,A_VDIV_UV=,A_POS=,A_CPL=,B_…,TRIG_SRC=,TRIG_SWEEP=,TRIG_SLOPE=,TRIG_LVL=,HPOS_PS=,A_PROBE=,B_PROBE=,A_PROBE_X=,B_PROBE_X=,VDIV_REF=ADC` | live settings (RAM image) |
| `#MEAS[,A\|B]` | `#OK,MEAS,<ch>,CAP=,STATE=,ROLL=,PARTIAL=,SRC=STOCKENGINE,UNIT=UV,SCALE=NOMINAL,REF=ADC,PROBE_X=[,BASIS=RESAMPLED],CAL=,VALID=[,PP=,MAX=,MIN=,AVG=,RMS=,TOP=,BASE=\|TOP=NA,BASE=NA,TIMING=NOMINAL,FREQ_UHZ=,PER_PS=,THI_PS=,TLO_PS=,DUTY_PM=,PAIRS=\|TIMING=NA]` | stock measurement engines run on the retained capture |
| `#WAV3,1` | `#OK,WAV3,1,ENC=U8OFF128,MASK=,CNT=,LEN=,RUN=,MODE=,REF=,EXP=,LIVE=,CAP=,SRC=SAMPLES,STATE=,AGE=,TBIDX=,TB_NS=,VDIV_A_UV=,VDIV_B_UV=,TRIG=src/slope/sweep/lvl,CAL=,TIMING=NOMINAL\|NA,DT_PS=,DATA=<hex A><hex B>` | raw 8-bit ADC samples of the snapshot (A then B, no separator) |
| `#WAV2,1` / `#WAV2,2` | `#OK,<320-byte header hex>,<A: 300 row_lo + 300 row_hi bytes hex>[,<B …>]` | **display rows** (not samples): `,1` main view, `,2` zoom second view. Header byte 0 = run state, byte 2 = CH-B present, rest 0 |
| `#AUTO?` | `#OK,AUTO,READONLY=1,STATE=,STAGE=,ITER=,HOLD=,RUNS=,ERR=,REMOTE=DENIED,VALIDATED=0` | AUTO status only |
| `#FREQ?` | `#OK,FREQ,READONLY=1,SRC=FPGA-REG18-19,STATE=BUSY\|VALID\|INVALID\|UNAVAILABLE,COUNTER=,TIMECNT=,POLLS=[,RAW=],UNIT=UNKNOWN,VALIDATED=0` | raw counter reporting; no unit, range or accuracy is claimed |
| `#GEN?` | `#OK,GEN,READONLY=1,EN=,TYPE=,FREQ01=,DUTY=,AMP=,FAULT=,OUTSTATE=` (R25-R1: `OUTSTATE` 0 UNCONFIRMED, 1 OFF, 2 ON, 3 UNKNOWN = software knowledge of the last acknowledged reg-6 write, not physical confirmation) | generator status only |
| `#REC?` | `#OK,REC,READONLY=1,STORE=NOR,LIVE=0,COUNT=,CAP=,OPEN=NONE\|…` | saved-record index summary |
| `#REC,<n>` | `…,OPEN=n,SLOT=,TB_IDX=,CHMODE=,MODE_EF=,WIN_FIRST=,WIN_LAST=,A_PROBE=,B_PROBE=,KIND=DISPLAYROWS,RAW=0` | opens record n **for viewing only** (the instrument shows "SAVED RECORD n/N … NOT LIVE"); metadata only over USB; never exported as a live capture |
| `#REC,CLOSE` | as `#REC?` | returns the display to the live acquisition |
| `#FREEZE` / `#UNFREEZE` | `#OK` / `#ERR,UNAVAILABLE,NODATA` | pin the latest snapshot so successive `#MEAS`/`#WAV3`/`#WAV2` refer to the same capture (`REF=`); unfreeze releases it |

`#REC` errors: `#ERR,REC,CODE=<n>` with `-100` arg, `-101` index invalid/uninitialised (the stock firmware would **write** a fresh index here; native never does), `-102` no such record, `-103` slot, `-104` erased slot, `-105` malformed (rejected by plausibility checks; the format has no checksum), `-106` flash read error or no reader.

## 3. Remote settings changes (the only state-changing commands)
`#RUN`, `#STOP`, `#SINGLE`, `#TB,+|-`, `#CHSEL`, `#CHMODE`, `#RANGE,A|B,+|-`, `#POS,A|B,+|-`, `#CPL,A|B`, `#TRIG,SRC|SWEEP|SLOPE|LVL`, `#HPOS,+|-`, `#PROBE,A|B`, `#ZPAN,+|-` (FW-DEV-01, additive within PROTO=2: moves the zoom window by one tenth of a zoom-timebase division (stock step, `s[0x148]`); `#ERR,GATED` when zoom is not active or the instrument is not in RUN, `#ERR,LIMIT` at the clamp; native control, not a stock command). All go through the same validated, transactional path as the physical keys (`app_ctl_adjust`): replies `#OK`, `#ERR,LIMIT`, `#ERR,GATED` (not ready / fault / wrong mode), `#ERR,UNSUPPORTED`, `#ERR,REFUSED`. `#RUN`/`#STOP` answer `#OK,ALREADY` when already in that state and `#ERR,STATE` for `#RUN` during SINGLE. A refused change leaves the settings image untouched; a failed hardware re-configuration does **not** roll the hardware back (RAM restoration is not hardware rollback) and the capture is re-validated before any data is shown as live. `#PROBE` changes only the display/export ratio metadata (no re-acquisition).

## 4. Explicitly denied or absent
`#KEY,<1..17>[,S]` → `#ERR,DENIED` always. `#GEN` (any remote generator control) → `#ERR,DENIED`. `#AUTO` → `#ERR,DENIED` (AUTO is local-key only). `#MODE` → `#ERR,UNSUPPORTED`. No memory/flash/FPGA/calibration access exists (`#ERR`). `#WAV3,n` with n≠1 → `#ERR,UNSUPPORTED`; `#WAV2,n` with n∉{1,2} likewise.

## 5. Capture representations, units, reference planes, validity
| Item | Representation | Reference plane / units | Validity rule |
|---|---|---|---|
| `#WAV3` samples | unsigned 8-bit codes, `0x80` = offset zero, `ENC=U8OFF128` | **ADC input** (after the instrument's attenuator/gain stage; probe ratio **not** applied) | published only after a fully successful capture; refused with `UNAVAILABLE,{FAULT\|ROLL\|ROLLRAW\|INTERPRAW\|COUNT\|NODATA}`; resampled (fast-timebase) and roll data are never exported as raw samples |
| `VDIV_x_UV` | microvolts per division, stock nominal table | ADC-input referred; calibration is **not** applied (`CAL=STOCKDEFAULT` or `REC-UNVERIFIED`); no voltage accuracy is claimed | |
| `#MEAS` values | signed microvolts (`UNIT=UV`) | ADC-input referred (`REF=ADC`); tip value = value × `PROBE_X` (applied exactly once, by the reader) | `VALID=1` only when the stock engines ran on the capture of the **current** settings epoch; `TOP/BASE=NA` when the item mask excludes the engine; `BASIS=RESAMPLED` for fast-timebase captures |
| Timing (`DT_PS`, `FREQ_UHZ`, `PER_PS`, …) | picoseconds / micro-Hz | **nominal**: derived from the nominal timebase and an inferred window geometry (`TIMING=NOMINAL`); not a measured time base; `TIMING=NA` when the geometry is unknown/partial | |
| `#WAV2` rows | 8-bit row codes 0..255 of the stock display record (255 − code semantics as the stock record) | display coordinates, not volts | `NODISPLAY` when the display record is not current; zoom view `NOZOOM` unless valid for the current epoch |
| `STATE` | `LIVE` = latest snapshot of the running current configuration; `RETAINED` otherwise | | `AGE` = completed captures since the snapshot; `CAP` = acquisition sequence number; `EXP` = export counter; `LIVE=0/1` |
| `#FREQ?` | raw FPGA counter words | **unit and reference clock unknown**; never presented as Hz | `STATE=VALID` only means the read-out completed with non-zero words |
| `#REC` | stored display rows + stored settings, read from flash | stored data, `LIVE=0` always | rejected when malformed; never merged into live settings |
Flags to honour in a reader: `STATE`, `LIVE`, `AGE`, `PARTIAL`, `ROLL`, `INTERP`, `LIMIT`, `VALID`, `CAL`, `TIMING`, `REF`. The PC utility `tools/dso_pc.py` enforces reply consistency (hex length/mask/count) and refuses partial data; it requires a real connected instrument and has no simulated mode.

## 6. Startup milestones (`#STATUS BOOT=` bitmask, UART2 `MS <NAME>` lines, LCD `BOOT 0x…` until the first capture)
bit0 ENTRY, 1 CLOCK, 2 MMU, 3 MEM, 4 LCD, 5 FPGA_XPORT, 6 FPGA_LINK, 7 FE_READY, 8 ACQ_READY, 9 USB, 10 LOOP, 11 FAULT, 12 USB_FAIL, 13 NOR_FAIL. Sticky; evidence of progress only. `tools/dso_pc.py boot` decodes them (needs USB, so first-boot observation relies on UART2/LCD).
