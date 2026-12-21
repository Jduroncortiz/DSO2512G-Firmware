# V10-R16 — Native USB communication and PC interoperability

**EXPERIMENTAL. NOT PHYSICALLY VALIDATED. No USB enumeration, transfer, interrupt or host-driver behaviour has ever been observed on hardware.** Offline evidence only: static stock analysis, host tests against a register *model*, ARM compile/link. Not a flash image; not ready to flash. No push, no new modified-stock revision.

Evidence classes: S stock-identified, R reconstructed, H host-tested, I inference, U unknown, HW hardware-validated (none).

## 1. Baseline and result
| Item | Value |
|---|---|
| Baseline | `v10-r15` @ `62feb1c` |
| Branch | `v10-r16` (local, scratch clone, fetched into `C:\GitHub\DSO2512G-Firmware`); checkpoints: `a080e50` (USB stack + app integration + tests), later docs commit = tip of `v10-r16` (`git log v10-r16`) |
| Unchanged | `main` `6461034`, `v10-r13` `6a4b5e8`, `v10-r14` `9796eaa`, `v10-r15` `62feb1c`, tag `v10-developer-preview-r8.1`, frozen R8.1 artifacts (hash check: 0 non-OK) |
| `v10_app.bin` | see section 12 |

## 2. What was built
| File | Role | Stock dependency |
|---|---|---|
| `shared_f1c100s/include/usb_hw.h`, `src/usb_hw.c` | MUSB register map (offsets match the stock accessor leaves `0x80003F90..0x80004764`), 16-bit accessors | none |
| `usb_dev.h/.c` | descriptors, standard requests, CDC-ACM class requests (portable, no hardware) | none |
| `usb_musb.h/.c` | controller driver: init, connect, bus events, EP0 state machine, bulk endpoint, FIFO allocation | none (S evidence re-expressed) |
| `usb_cdc.h/.c` | byte transport: RX/TX rings, fragmentation, backpressure, watchdog, connection epoch | none |
| `dso_snap.h/.c` | coherent two-slot snapshot contract | none |
| `dso_proto.h/.c` | command protocol (PROTO=2) | none |
| `targets/v10_app/app_usb.c/.h` | glue: snapshot publisher (`app->on_capture`), info and control hooks | uses `app_ctl_adjust` |
| `tools/dso_pc.py`, `tools/test_dso_pc.py` | PC utility (needs a real port) and parser test | n/a |

## 3. Review of the existing USB reconstruction (R8.1) — dependency map
| R8.1 component | Class | R16 treatment |
|---|---|---|
| line assembly (96 B, CR/LF, non-`#` ignored), `gen3_parse_u32`, case-insensitive match | portable protocol logic | re-expressed in `dso_proto.c` (same semantics) |
| reply state machine (atomic reply, no new command until queued), `put_dec/put_str` approach | portable | re-expressed (streaming from the snapshot, no libc/division helpers needed for text) |
| WAV3 / WAV2 frame formats, `#KEY` syntax and denial, `#FREEZE/#UNFREEZE` | reusable command parsers/formats | kept compatible; WAV3 extended with fields (section 7) |
| descriptor structure, CDC class request semantics | descriptor definitions | new native descriptors (`usb_dev.c`); stock set used as evidence |
| `gen3_usb.c` (RX ISR hook on the original stack, TX ring, descriptor sync, epoch) | stock-dependent (stock ISR/EP0 handler/tables via `binding.h`) | replaced by `usb_musb.c` + `usb_cdc.c` |
| `gen3_acq_refresh` (hook `0x8001747C`), stock worker `LIVE` request | stock-dependent | replaced by the snapshot published after each valid capture |
| modal "usb connect" screen `0x8001FD7C`, `#MODE,LIVE|MSC|CDC`, key-injection hooks | stock UI | not reproduced; `#MODE` → `#ERR,UNSUPPORTED` |
| controller register access | controller-specific | `usb_hw.h` / `usb_musb.c` |
R8.1 defects deliberately not repeated: bulk wMaxPacketSize 512 at full speed (native: 64 at FS, 512 at HS, derived from the negotiated speed and re-evaluated after every bus reset), stale max-packet tables after HS↔FS renegotiation (state reset on bus reset), stock FAT-format risk (no MSC), unbounded `TXPKTRDY` polling (native: one packet per service call, never waits).

## 4. Native controller driver (`usb_musb.c`)
Init order follows the stock `usb_set_mode` (S): CCU `0x01C200CC |= 2` then `|= 1`, `0x01C20060 |= 1<<24`, `0x01C202C0 |= 1<<24`; PHY tuning writes (0x0C,1,1 bit), (0x20,0x14,5 bits), (0x2A,3,2 bits) through `0x01C13410` using the stock access pattern (32-bit read, byte write; the stock quirk that the byte write drops the address bits is replicated literally — whether that is intended is **U**); SRAM map `0x01C00004`; ISCR sequence (`0x10C00`, `0x20000`, `0xC000`, `0x3000`); VEND0=0 (PIO); interrupt enables cleared and flags cleared; SOFTCONN off; HSEN; INTRUSBE `0x27` (+ disconnect, observed-only); INTRTXE EP0; SOFTCONN **last** (host-tested: it is the final controller write).
* **Bounded, no speculative MMIO:** there are no wait loops in the driver at all; every service call performs a bounded number of register accesses. The only addresses written are the USB block, the three USB clock/reset gates and the SRAM map word (host-tested whitelist; SPI0 flash, GPIO and the FPGA SPI are never touched).
* **Bus events:** reset (state reset, `FADDR=0`, EP0-only interrupt enables, speed re-detected at the first EP0 event from POWER bit 4 as stock does), suspend/resume (counted, acknowledged), disconnect (state dropped, epoch advanced).
* **EP0:** SETUP read through FIFO0, IN data in 64-byte chunks, zero-length packet when the data length is a multiple of 64 and shorter than `wLength` (new; stock does not), `DATAEND` signalling, SETUPEND/SENTSTALL recovery, `SET_ADDRESS` applied to `FADDR` **after** the status stage (stock applies it before; native follows USB 2.0 §9.4.6 as other MUSB drivers do — **I**, untested on this silicon).
* **Endpoints at `SET_CONFIGURATION`:** EP1 TX (bulk IN) and RX (bulk OUT), TXCSR `0x2048`/RXCSR `0x90` (S), MAXP by speed, double-buffered exact FIFO sizes (2×maxp: 1024 B at HS), allocation from offset 64 upward (initial offset **I**: the stock allocator's initial value was not found); EP2 (interrupt IN, 16 B) is configured so that host polls NAK, but nothing is ever sent on it (CDC `SERIAL_STATE` notifications are not implemented). Endpoint halt (SET/CLEAR_FEATURE) is mapped to SENDSTALL / CLRDATATOG.
* **Supported speeds:** HS and FS, chosen by the controller; FS operation is untested **U**. Low speed is not applicable.
* **Unresolved controller behaviour (U):** whether the first EP0 interrupt after reset is a valid moment to read the speed bit; real FIFO/TXPKTRDY timing; behaviour when the IN FIFO is double-buffered and `FIFONE` semantics; suspend/resume side effects on the acquisition; VBUS/ID forcing in ISCR (copied from stock, correctness for a bus-powered host connection untested).

## 5. Interrupts, ownership, scheduling
The native app has **no interrupt infrastructure** (`start.S` masks IRQ/FIQ and installs no vectors; the main loop is polled). Stock registers the USB IRQ (source 26) through the INTC enable word `0x01C20420` / priority `0x01C20460` (S). R16 deliberately uses a **polled** service: it is the same bounded body an ISR would run, it needs no vector table, no shared-state locking between interrupt and main context, and cannot starve the acquisition timers/LCD/key scan. All state (rings, snapshot slots, parser) is owned by the main loop. The IRQ route is documented and not enabled (enabling it needs a vector table, an interrupt-safe `usb_musb_poll` split and hardware validation).
* **Latency risk (U, important):** the main loop pacing (20 ms blocking delay) was replaced by a wait that services USB, but `app_step` (FPGA SPI transfers) and `app_view_draw` (LCD) run to completion; their worst-case duration is not measured. USB control requests tolerate hundreds of ms, bulk traffic only stalls (NAK) while the loop is busy. A measurement procedure is in `docs/V10_R16_USB_PERFORMANCE_PROCEDURE.md`.
* USB failure never affects the instrument: `app_usb_init` errors leave the app running with USB inactive.

## 6. Enumeration, descriptors, identity
* Device: bcdUSB 2.00, class 2 (CDC), EP0 maxp 64, bcdDevice 1.00, strings: manufacturer "DSO2512G native firmware (experimental, unofficial)", product "DSO2512G V10 native CDC", **no serial number** (the instrument has per-unit identifiers; they are not exported).
* Configuration (67 bytes, self-powered, 100 mA): interface 0 CDC communication (ACM, call management, union), interrupt IN `0x82` (16 B, 10 ms), interface 1 data, bulk IN `0x81` and OUT `0x01` (64 B FS / 512 B HS). Device-qualifier and other-speed descriptors are provided and consistent with the active configuration (tested for both speeds). No IAD (single function, not required).
* Requests handled: GET_STATUS (device/interface/endpoint), CLEAR/SET_FEATURE (endpoint halt only), SET_ADDRESS, GET/SET_CONFIGURATION (0/1), GET/SET_INTERFACE (alt 0), GET_DESCRIPTOR (device, configuration, string, qualifier, other-speed); CDC: SET/GET_LINE_CODING (stored, no effect on the link), SET_CONTROL_LINE_STATE (DTR/RTS recorded), SEND_BREAK not advertised → stall. Everything else stalls.
* **VID/PID provenance and rights:** the stock firmware reports `0x0483:0x5740`, which are STMicroelectronics' vendor ID and its virtual-COM PID. This project does **not** own or hold a licence for them. They are kept only as a default (`USB_DEV_VID/PID`, compile-time overridable) so that existing host tools that match them can find the device; they **must be replaced** (own allocation or a sub-licensed PID) before any distribution of a flashable image. No VID/PID is claimed as ours. Host detection in `dso_pc.py` is by protocol identification (`#VER`), not by VID/PID.

## 7. Protocol PROTO=2 (native)
ASCII lines, `#`-prefixed, replies LF-terminated; a line not starting with `#` is ignored (R8.1). Case-insensitive. Syntax errors `#ERR`; legacy and unsafe commands (`#RMEM #WMEM #RFLASH #WFLASH #WFPGAREG(S) #RFPGAREG(S)`) are intentionally absent (`#ERR`); `#KEY,<1..17>[,S]` parses as in R8.1 and always answers `#ERR,DENIED`; `#MODE,*` → `#ERR,UNSUPPORTED`.
| Command | Reply |
|---|---|
| `#VER` | `#OK,V10-NATIVE R16 PROTO=2 EXPERIMENTAL` (modified-stock firmware answers `V2.0.5-III G3-USB-0.2 EXPERIMENTAL`; the string is not spoofed) |
| `#CAPS` | protocol, command list, WAV formats, unsupported list |
| `#STATUS` | phase (BOOT/NOCONFIG/RUN/FAULT), run, front-end readiness, last error, frames, faults, latest snapshot id, frozen, roll, link |
| `#SET?` | current settings (run/mode/ch-mode, timebase index and ns, per-channel range index/µV per division/position/coupling, trigger source/sweep/slope/level-mode, horizontal position in ps) |
| `#MEAS[,A|B]` | stock-engine measurements (see 8): `PP MAX MIN AVG RMS TOP BASE` in µV (`SCALE=NOMINAL`), and, when timing is nominal, `FREQ_UHZ PER_PS THI_PS TLO_PS DUTY_PM PAIRS` |
| `#WAV3,1` | R8.1 header order `ENC MASK CNT LEN RUN MODE REF EXP LIVE CAP` then native additions `SRC=SAMPLES STATE AGE TBIDX TB_NS VDIV_A_UV VDIV_B_UV TRIG(src/slope/sweep/level) CAL TIMING DT_PS` then `DATA=` hex (A buffer then B buffer back-to-back as R8.1). `CAP` is now the acquisition-session capture number (R8.1: `NA`); `REF` is the snapshot id |
| `#WAV2,1` | R8.1 legacy framing (`#OK,` + 320-byte header hex + `,` + A rows + [`,` B rows]); total length 1,846 / 3,047 characters as R8.1 documents (host-tested) |
| `#FREEZE` / `#UNFREEZE` | pin / release the latest snapshot (new captures still publish, into the other slot) |
| `#RUN #STOP #SINGLE #TB,+|- #CHSEL #CHMODE #RANGE,A|B,+|- #POS,A|B,+|- #CPL,A|B #TRIG,SRC|SWEEP|SLOPE|LVL #HPOS,+|-` | `#OK`, `#OK,ALREADY`, or `#ERR,LIMIT|GATED|REFUSED|STATE|UNSUPPORTED` |
Errors for data commands: `#ERR,UNAVAILABLE,<NODATA|ROLL|FAULT|COUNT|NODISPLAY|NOCH>`; unsupported variants `#ERR,UNSUPPORTED`.
**Known incompatibilities with R8.1:** `#WAV2/#WAV3` frames of a live R8.1 session reflected the stock worker's buffers; native frames come from the snapshot; `#MODE` is gone; `CAP` and extra fields are new (parsers that expect exactly the R8.1 key list must tolerate unknown keys — `examples/wav3_parse.py` tolerance was not re-checked); `#WAV2` row content is built from the R13 display record (`row_lo/row_hi`); equivalence with R8.1's stock-block bytes is **U**.

## 8. Snapshot guarantees (`dso_snap`)
* Built only after a capture whose every FPGA transfer succeeded, whose sample buffers are valid and whose statistics are valid; otherwise **nothing is published** (tested: no capture record → no snapshot).
* One slot is written while the other (published) one stays intact; a slot being streamed or pinned by `#FREEZE` is never written; if both are busy the new capture is simply not exported (`skipped` counter) — the acquisition is never blocked and a stream is never altered (tested).
* Fields: snapshot id (`REF`), session capture number (`CAP`), application frame, settings epoch, channel mask, count, encoding `U8OFF128`, run/mode, timebase index and ns/div, range index and µV/div, coupling, trigger configuration, horizontal position, calibration provenance (`STOCKDEFAULT` or `REC-UNVERIFIED`; flash calibration is read-only and unverified), timing provenance, display record validity, per-channel stock measurements with their validity.
* **Retained vs live:** `STATE=LIVE` only if the app is running, in RUN phase, the settings epoch equals the snapshot's and the snapshot is the newest; otherwise `RETAINED` (`LIVE=0`, `AGE` in frames). A retained waveform is never presented as new (its `REF`/`CAP` are unchanged).
* **Roll mode** (superseded in R21: WAV2 and MEAS are exported for roll captures, raw WAV3 stays unavailable; the R16 label "roll ring fetch" was incorrect, see `V10_R21_REPORT.md`).
* **Timing:** reported as `TIMING=NOMINAL` with `DT_PS = tb_ns·10⁶/G14` only when the capture window geometry exists (G14 = 25000·n/window is an INFERENCE from stock fetch code, R15); otherwise `TIMING=NA,DT_PS=NA`. Never "measured".
* Voltages: `SCALE=NOMINAL` (stock default calibration constants, per-mille gain applied as stock does); no physical accuracy claim.
* Data/metadata coherence is enforced by construction (single copy step, single publication). Not hardware-validated: the capture-path itself is as validated as R15 (not at all on hardware).

## 9. Waveform export
`#WAV3,1` exports **raw sample buffers** (`SRC=SAMPLES`): the bytes read from the FPGA into the A/B buffers, offset-binary `U8OFF128`, channel A first then B; count ≤ 3000. `#WAV2,1` exports the **display-reduced** 300-column records (min/max envelope rows) — the same R8.1 framing, never labelled raw. Hardware max/min envelopes (the `build_waveform` envelope path used by roll mode) are not exported as raw samples. Hex is retained (compatibility, human-readable, ~2× overhead: 6 KB raw → 12 KB text per frame) — a future binary frame (length-prefixed, with a CRC) would halve the traffic and remove hex encode work; it was **not** added so as not to replace the compatible protocol merely for a new format. Frames are streamed straight from the snapshot in ≤96-byte pieces into the TX ring (no intermediate full-frame copy).

## 10. Remote configuration
Mapped one-to-one to `app_ctl_adjust` (the physical-key path: validated, transactional — on failure the settings image is restored; readiness/phase/mode gates inside; the front end is re-applied before the next capture; a failure of that re-application takes the app to its existing FAULT state). Not provided: AUTO setup, zoom, probe attenuation, roll, memory/MMIO/FPGA register access, flash write/erase, calibration changes, key injection. Absolute setting commands are not provided (relative steps only, as the keys). Not exercised on hardware.

## 11. PC applications and compatibility
See `docs/V10_R16_PC_COMPATIBILITY.md`. Summary: the community PC applications (`DSO2512G-APP-beta76`, `Flash-Tool-v1.5`, `Waveform-Creator-v1.1`) are **not present** in the repository and were never analysed (R7 notes list them as unexamined); no claim of compatibility is made. `tools/dso_pc.py` is the only validated-by-parser-test client. It exits with an error without a real port; there is no simulation mode.

## 12. Build and test results
* ARM: `make all undef-app` — "no undefined symbols"; `-Os -Wall -Wextra -Werror`, freestanding, no libc.
* `v10_app.bin`: 62,880 B, SHA-256 `026263cd7ccbc11c05d8b2ef70098f0c56835cf529d0c0657064b0a4b07dd454`. `lcd_bringup.bin` unchanged: `00fbd7c28235eca747ee7d5a31c5c06ab5aced7a5c5bf98755ab753790f58cdb`. Image: 62,856 B text, 30,756 B bss (RX 1 KB + TX 2 KB rings, 2 snapshot slots ≈ 14 KB, snapshot control).
* Host: `hosttest-r16` 7,052 + 6 checks, 0 failures (descriptors for both speeds, request handling, init write order/whitelist, EP0 flow incl. ZLP rule and deferred `FADDR`, CDC backpressure/fragmentation/watchdog/reset recovery, protocol formats and errors, slot discipline, transport-loss recovery); `tools/test_dso_pc.py` OK; all earlier suites unchanged and passing (`hosttest`, `-r5 -r9 -r10 -r12 -r13 -r13wf -r13app -r14key -r14meas -r15key -r15meas`, `arm_build hosttest-g3`).
* The register model in the test is a minimal MUSB model written for isolated driver tests. It is **not** a simulated oscilloscope and contains no acquisition source or generated waveform; protocol frames use fixed byte patterns.

## 13. Remaining hardware assumptions and required physical validation
1. Controller init as copied from stock actually enumerates when run natively (clocks, PHY tuning, ISCR forcing, SOFTCONN).
2. Speed detection moment and FS/HS packet sizes; FIFO allocation start offset 64 (I); double-buffered 1 KB FIFOs fit the SRAM.
3. EP0 behaviour: ZLP rule, `FADDR` after status, SETUPEND recovery, stall bits.
4. Bulk IN/OUT: `TXPKTRDY` handshake, NAK backpressure, host driver behaviour (Windows usbser, Linux cdc_acm) with the descriptors and with absent VID/PID ownership.
5. Main-loop latency (LCD draw, FPGA transfers) versus USB service interval; sustained throughput; effect of USB activity on trigger timing and key scan.
6. Remote-configuration side effects on a live acquisition.
7. Everything in R15's open list (sample window geometry, roll ring fetch, probe attenuation, AUTO setup, zoom, front-end bits 14/15/17/23, key mappings) — unchanged.
No physical test was run; none is authorized by this assignment.

## 14. Safety statement
SPI0 flash untouched (no code path in the USB stack touches it; whitelist test). No FPGA register writes were added. `#KEY` stays denied; no memory/MMIO/flash/calibration access over USB. No watchdog change. Persistent data remains read-only. Not ready to flash.
