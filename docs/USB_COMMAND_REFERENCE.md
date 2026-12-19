# USB command reference (Track B, R8.1)

**DEVELOPER PREVIEW — NOT PHYSICALLY VALIDATED.** This reference was written from the source (`reconstructed_firmware/gen3_pcb1011/gen3_cmd.c`, `gen3_wav3.c`, `gen3_wave.c`, `gen3_key.c`, `gen3_usb.c`) and host tests. Every example below is **constructed from the implementation's format**; none is a capture from an instrument and sample values are illustrative. Evidence: **R/H** unless stated.

## 1. Enumeration expectations
* Class: CDC-ACM serial device from the *stock* V2.0.5-III descriptor set (mode 2): VID 0x0483, PID 0x5740 (**S**), bulk-IN 0x81, bulk-OUT 0x01, interrupt-IN 0x82.
* Bulk max packet size follows the negotiated speed: 512 (high speed) or 64 (full speed). The stock descriptor blob always says 512; the extension rewrites the five RAM copies of bulk descriptors to the live speed before the host reads them (**S/R/H**). Real host behaviour: **U**.
* Baud rate / line coding are irrelevant (USB CDC); the extension does not use them.
* The extension never starts USB at boot. CDC starts only when the user opens the stock **"usb connect"** screen. In the unmodified firmware that screen offers mass storage; in this build it selects CDC instead (mass storage remains reachable, see `#MODE,MSC` and the key fallback).

## 2. Connection procedure
1. On the instrument, open the stock USB-connect screen (the stock UI action that reaches `0x8001FD7C`).
2. Connect the USB cable (either order; each connect/disconnect/bus reset starts a new **connection epoch**: rx/tx rings, partial line, pending reply, WAV streaming/freeze state, pending LIVE request and all queued remote keys are dropped).
3. Open the CDC port with any serial terminal (115200 8N1 is conventional but ignored).
4. Send `#VER`. In the stock screen the main loop is stopped, so waveform commands return the **last** snapshot taken before the screen was opened (`LIVE=0`).
5. Optional: send `#MODE,LIVE` (see §4). The reply is sent, then the stock screen returns to the main loop and acquisition resumes with CDC still active. **LCD repaint, link survival, acquisition resume and settings persistence are unverified on hardware (U).**

## 3. Syntax
* Input: ASCII lines terminated by CR or LF. A command begins with `#`; lines not starting with `#` are **ignored without reply**. Command names are case-insensitive. Arguments are comma-separated; at most two arguments are parsed.
* Maximum line length 96 bytes; a longer line yields `#ERR` when its terminator arrives. Empty lines are ignored.
* Output: every reply ends with `\n` (LF only). `#OK[,…]` on success; `#ERR[,CODE]` on failure.
* Commands are handled strictly one at a time: the next line is not processed until the previous reply has been fully queued/streamed. Unprocessed input waits in a 512-byte RX ring; overflow bytes are dropped (counted internally). Clients should read each reply to `\n` before sending the next command.
* Numeric arguments are unsigned decimal; empty, non-digit or 32-bit-overflowing values are rejected (`#ERR`).

## 4. Commands

| Command | Reply | Notes |
|---|---|---|
| `#VER` | `#OK,V2.0.5-III G3-USB-0.2 EXPERIMENTAL` | Any argument → `#ERR`. |
| `#MODE,LIVE` | `#OK,LIVE` · `#OK,LIVE,ALREADY` · `#ERR,MSC` · `#ERR,NOSCREEN` | Opt-in non-modal CDC. `NOSCREEN`: not inside the stock USB screen / no valid saved context. `MSC`: mass storage already selected. Cancelled if the link changes before it executes. |
| `#MODE,MSC` | `#OK,MSC` · `#ERR,NOTMODAL` | Selects stock mass storage after the reply drains (CDC link then drops). Refused while LIVE (`NOTMODAL`). Stock FAT bring-up may format the internal disk if mounting fails (stock behaviour). |
| `#MODE,CDC` | `#OK,CDC` · `#ERR,POWERCYCLE` | `POWERCYCLE`: MSC is active; power-cycle to return to CDC. |
| `#WAV3,1` | frame, §5 | Raw buffer snapshot export. |
| `#WAV2,1` | legacy frame, §6 | Display-waveform export (post-processed, 300 columns). Other modes → `#ERR,UNSUPPORTED`. |
| `#FREEZE` | `#OK` | Take a snapshot now and keep serving it to `#WAV2,1` until `#UNFREEZE`. |
| `#UNFREEZE` | `#OK` | |
| `#KEY,<1..17>[,S]` | `#OK` · `#ERR,DENIED` · `#ERR,BUSY` · `#ERR` | **Every key is `DENIED` in the ARM build** (allow mask 0). Codes are physical key-matrix codes; `S` adds the modifier flag. Out-of-range code or bad syntax → `#ERR`; queue full (32) → `BUSY`. |
| anything else | `#ERR` | Includes legacy MOD commands (`#ECHO`, `#FB`, `#DATA`, `#MEAS`, …). |

**Intentionally unsupported:** unrestricted memory/flash/FPGA access (`#RMEM`, `#WMEM`, `#RFLASH`, `#WFLASH`, `#WFPGAREG(S)`, `#RFPGAREG(S)`). No command writes FPGA registers, GPIO or flash. No spoofing of any other firmware version string.

### Examples (constructed, not captured)
```
> #VER
< #OK,V2.0.5-III G3-USB-0.2 EXPERIMENTAL
> #wav3,2
< #ERR,UNSUPPORTED
> #WAV3
< #ERR
> #KEY,5
< #ERR,DENIED
> #MODE,LIVE
< #OK,LIVE
```

## 5. `#WAV3,1` — raw buffer snapshot (frame "WAV3 v1")
Request: `#WAV3,1`. Success reply (one line):

```
#OK,WAV3,1,ENC=U8OFF128,MASK=<hex>,CNT=<n>,LEN=<n>,RUN=<n>,MODE=<n>,REF=<n>,EXP=<n>,LIVE=<0|1>,CAP=NA,DATA=<hex>\n
```
Constructed example (CNT=4, buffer 0 only):
```
#OK,WAV3,1,ENC=U8OFF128,MASK=1,CNT=4,LEN=4,RUN=1,MODE=0,REF=57,EXP=3,LIVE=1,CAP=NA,DATA=80838689
```

| Field | Meaning |
|---|---|
| `ENC=U8OFF128` | Samples are unsigned bytes; the stock statistics code (0x80006AD4) interprets them as `byte − 128` (**S**). It is an encoding label only — **not calibrated voltage**. |
| `MASK` | Hex nibble. bit0 = stock buffer 0 present, bit1 = stock buffer 1 present (second read; only when CH-B read is enabled). |
| `CNT` | Samples per buffer (1..3000). |
| `LEN` | Payload bytes = `CNT` × number of buffers in `MASK`. `DATA` has `2×LEN` uppercase hex digits. |
| `RUN`, `MODE` | Stock settings run-state (0 stop, 1 run, 2 single armed) and acquisition-mode byte at the time of the snapshot. |
| `REF` | Number of snapshots (software copies) the extension has taken since power-up: a buffer refresh *observed*, **not** a proven hardware capture. |
| `EXP` | Number of `#WAV3` responses issued. |
| `LIVE` | `1` iff the stock acquisition worker is being called by the main loop (i.e. not inside the modal USB screen). **Says nothing about whether the data is new.** |
| `CAP` | An **unavailable** capture-sequence field, not an implemented counter: always `NA`, because no completion/ready flag was found in the stock worker. |
| `DATA` | Buffer 0 hex, immediately followed by buffer 1 hex when present. Order = first read, second read. |

Rules: a response is always one snapshot taken before transmission; while a response is streaming, new snapshots are skipped, so the transmitted copy cannot be overwritten by software. Hardware-level acquisition coherence (whether the stock buffers were complete/consistent when copied) is **unverified**. The stock MSC fallback and concurrent acquisition with CDC are implemented but **not physically demonstrated**. Errors:

| Reply | Cause |
|---|---|
| `#ERR` | Syntax (missing/extra/non-numeric argument). |
| `#ERR,UNSUPPORTED` | Version ≠ 1. |
| `#ERR,UNAVAILABLE,NODATA` | No valid refresh has been observed since power-up (initial state). |
| `…,RUNSTATE2` | Single-shot armed (stock worker does not read). |
| `…,WINDOW` | Stock window low > high. |
| `…,MODE1` | 300-point path: the exported buffers are not filled. |
| `…,COUNT` | Stored point count outside 1..3000. |

### Not provided (all **U**)
Volts or divisions; which BNC/ADC each buffer belongs to; interleaving; trigger position; sample rate/timebase; capture freshness. Calibration records live in flash (0x2B1000) and are not read by this interface.

### Distinguishing REF / EXP / LIVE / CAP
* Two `#WAV3,1` requests with the same `REF` returned the *same buffer refresh*; a larger `REF` means the stock worker ran again with a valid state. Neither proves a new FPGA capture completed — `CAP` exists to say so, and says `NA`.
* `EXP` counts your requests; it is independent of `REF`.
* `LIVE=0` with a changing `EXP` and constant `REF` is expected inside the modal USB screen.

## 6. `#WAV2,1` — legacy display-waveform framing
`#OK,` + hex(320-byte header) + `,` + hex(A1 300 B + A2 300 B) [`,` + hex(B1 300 B + B2 300 B) when CH-B enabled] + `\n`. Total 1,846 characters (CH-B off) or 3,047 (CH-B on), including `\n`. Header: byte 0 = run state, byte 2 = CH-B enable (1/0); all other header bytes are 0 (not a copy of the settings struct). The 300-column arrays are the stock *display* waveform blocks (post-processed), **not** raw ADC data. `#FREEZE` makes repeated `#WAV2,1` return the same snapshot.

## 7. Raw export vs calibrated measurement vs freshness
| Question | Answer |
|---|---|
| Is `#WAV3,1` raw? | Yes: the bytes the stock worker read from the FPGA (post-copy), before display processing. |
| Is it calibrated voltage? | No. Offset-binary counts only; gain/offset/probe factor not applied or known (**U**). |
| Is it guaranteed to be a new capture? | No. See `REF`/`CAP` above. |
| Is it safe to poll continuously? | Software-wise it only copies RAM and uses the TX ring (**H**); the effect on real acquisition timing is untested (**U**). |

## 8. Supported vs unsupported — summary
Supported (software-level): `#VER`, `#MODE,{LIVE,MSC,CDC}`, `#WAV3,1`, `#WAV2,1`, `#FREEZE`, `#UNFREEZE`, `#KEY` (denied). Unsupported: everything else, including all memory/flash/FPGA register access and any voltage/measurement commands.

## 9. Parsing example
`examples/wav3_parse.py` parses a `#WAV3,1` reply line into fields and signed counts. It was exercised only on the constructed frame above and on host-test-format frames.
