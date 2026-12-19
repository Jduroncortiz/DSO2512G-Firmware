# V10 R7 report: modified-stock USB candidate (DSO2512G V10.1.1-III, stock V2.0.5-III)

Tags (EVIDENCE_CLASSES.md): S stock-identified, R reconstructed from disassembly, H host-tested, I inference, U unknown, HW hardware-validated.
**HW: nothing in this report is hardware-validated.** The candidate is NOT physically validated and must not be programmed before the prerequisites in HW_EVALUATION_R7.md.

## 1. Candidate
`candidates_r7/G3_USB_CANDIDATE_R7_APP_IMAGE_NOT_VALIDATED.bin` = stock app image (0x20 header + pinned body, SHA-256 of body 34ea72ac...) with the deterministic patch `gen3_v205III.manifest.json` + `gen3_append.bin` applied. It is an **application-region image only** (not a full flash image, no SPL, no layout), so it cannot be programmed as is.
Result body hash prefix 7545a85959cd21c9; file SHA-256 fe554c7e799676671cd0d729d1c09d70d14784157af7e88bffd3a179edcdab77. 14 edits, payload 6544 B, extension region now 32 KiB (0x81209000-0x81211000, text 5892 + rodata 508 + data 4 + bss 13140), heap base 0x81211000.
Verification (H, software only): `verify_gen3_patch.py` ALL PASS (apply/revert byte-exact, refusal of patched/unknown/in-place, determinism, hook decode incl. the two conditional `bleq` sites keeping their EQ condition, scatter and heap layout), `check_scatter_layout.py` identical RW/ZI after startup, Gen-III host tests, R5 host tests, V10 host tests all pass. Donor-image verification is still pending (donor file not available): body hash equals the pinned value, but `tools/verify_stock_baseline.py` has not been run on the real donor.

## 2. Runtime USB descriptor correction (implemented; S/R/H)
Affected bytes (S: decompressed RW image at 0x8009E094; each is a 7-byte bulk endpoint descriptor `07 05 <addr> 02 00 02 00`, bytes 4..5 = wMaxPacketSize):
| Config (RAM copy) | EP | Descriptor address | MPS bytes |
|---|---|---|---|
| CDC 0x8009E400 (2 IF, 75 B) | 0x81 | 0x8009E43D | 0x8009E441/2 |
| CDC | 0x01 | 0x8009E444 | 0x8009E448/9 |
| class 0x0E 0x8009E5E8 (306 B) | 0x81 | 0x8009E65B | 0x8009E65F/60 |
| MSC 0x8009E7F0 (32 B) | 0x81 | 0x8009E802 | 0x8009E806/7 |
| MSC | 0x01 | 0x8009E809 | 0x8009E80D/E |
**Reconciliation:** R6 listed five descriptor locations but wrote "four pairs": the four were CDC+MSC; the class-0x0E configuration's single bulk endpoint was omitted. There are five endpoint descriptors = five (lo,hi) pairs = ten bytes; all five are handled. Walking all 306 bytes of the class-0x0E configuration found no further endpoint descriptor (S).
Not changed: HID configuration 0x8009E5BC interrupt endpoints at 0x8009E5D7/0x8009E5DE (also 0x0200; an interrupt endpoint above 64 B is out of spec at full speed but the HID mode is not used by the candidate and was not exercised) and the CDC notification endpoint (0x000A).
Mechanism: hook `bl 0x800201D8` at 0x800205C8 (the ISR's EP0 call, reached on every EP0 interrupt) -> `gen3_usb_ep0`: read the live speed with the stock leaf 0x8000430C (MUSB POWER bit 4: 3 = HS, 2 = FS), then `gen3_usb_desc_sync`, then the original handler. It runs before any GET_DESCRIPTOR is processed (I: EP0 interrupts are the only way a setup packet is serviced). The sync verifies all five sites (header bytes, endpoint address, bulk, MPS is 0x200 or 0x40) **before writing anything**; any mismatch -> no write, refusal counter. FS -> 0x0040, HS -> 0x0200 (restores the stock bytes exactly), unknown speed -> untouched. Idempotent and recomputed from the live bit on every call, so repeated resets and FS<->HS changes are followed. Stock itself only programs the controller's max-packet table (0x8009E5B4/8) once, when its state byte 0x8009E591 is 0 (S); whether that state byte is cleared on reset was not established (U), so a speed change between connections could leave the controller table stale (stock behaviour, left alone).
Tests (H): HS no-op, FS patches exactly five sites and only the ten MPS bytes, idempotent, FS->HS restores byte-identical image, repeated changes, one corrupted site / wrong MPS refused with zero writes, neighbouring HID/notification endpoints untouched, EP0 wrapper patches first and then calls the original handler.
Open (U/HW): the exact moment the POWER HS bit is valid after a reset (stock reads it in the same place, so equal), and whether a given host accepts the result - needs enumeration on real hardware.

## 3. `#WAV3,1` (implemented; S/R/H; no FPGA commands are issued)
Source: stock buffers filled by 0x8001747C -> 0x8000F7DC: buffer 0 = 0x801EDB80 (first read), buffer 1 = 0x801EF6D8 (second read, only when settings[2]==1 and settings word [0x78] != 0); count word 0x8009E360 (struct 0x8009E350+0x10); max 3000 per buffer (S/R).
Capture point: the two main-loop `bleq 0x8001747C` sites (0x8001589C, 0x80015A38) are hooked; the wrapper evaluates the stock early-exit predicates, calls the original unchanged, and immediately copies the buffers into the extension's own memory (the worker and the extension run in the same cooperative main loop; the ISR never touches these buffers: I). A response streams from that copy; a refresh arriving while a response is streaming is skipped, so a response is always one coherent snapshot.
Valid only if: run_state != 2, window lo <= hi, mode byte [0xEF] != 1 (mode 1 is a 300-point path that does not fill the buffers), count 1..3000.
Frame: `#OK,WAV3,1,ENC=U8OFF128,MASK=<hex>,CNT=<n>,LEN=<n>,RUN=<n>,MODE=<n>,REF=<n>,EXP=<n>,LIVE=<0|1>,CAP=NA,DATA=<hex buf0>[<hex buf1>]\n` (MASK bit0/bit1 = stock buffer 0/1; LEN = payload bytes). Errors: `#ERR` (syntax), `#ERR,UNSUPPORTED` (version != 1), `#ERR,UNAVAILABLE,<NODATA|RUNSTATE2|WINDOW|MODE1|COUNT>`.
Sequences: **REF** = coherent snapshots taken (a buffer refresh observed; incremented only for valid passes, not merely because 0x8001747C returned); **EXP** = responses issued; **CAP** = confirmed hardware capture sequence: **NA** (no completion flag exists in the worker: U). LIVE=0 after the stock modal USB screen has serviced the extension (acquisition stopped there): the last snapshot is still served, REF no longer advances.
ENC=U8OFF128 only reports how the stock statistics code reads the bytes (S: byte-128). Not claimed: volts, channel-to-BNC mapping, trigger position, sampling frequency (all U).
Compatibility: `#WAV2,1`, `#FREEZE`, `#UNFREEZE`, `#KEY` (denied by default), `#MODE`, `#VER` unchanged (H: existing tests pass).
Tests (H): no data -> NODATA, exact payload bytes, mask 1/3, each unavailable reason, 3000-point two-buffer response, refresh during streaming skipped and response unchanged, REF vs EXP independent, syntax/version errors, LIVE flag.
**Technical blocker for use on a real unit:** the only stock USB entry is the modal USB screen, which stops acquisition. In that state `#WAV3,1` can only return the last snapshot taken before the screen was opened (LIVE=0). Live data needs non-modal CDC (section 4).

## 4. Non-modal CDC (traced; not implemented, precise blocker)
Facts (S): the USB screen (entry 0x8001FD7C via 0x80018D7C, and 0x8000E64C via 0x8001FE30) saves sysParm (0x8001B708), draws "-- usb connect --", calls 0x80001168, 0x8000158C, 0x80001B68 and 0x8001165C, then `usb_set_mode(4)` (0x8001FE88; our hook turns it into CDC) and loops at 0x8001FDF0 forever: key scans, a timer-gated watchdog feed (0x800047F8 writes 0x14AF to 0x01C20CB0), no exit path. `usb_set_mode` itself is self-contained controller bring-up (clock/reset gates 0x01C20060/0x01C202C0 bit 24 in 0x800207D8, PHY/endpoint setup, IRQ 26 registration at 0x8001FF24); the ISR (0x800204A8) handles reset, suspend/disconnect (active=0) and EP0/bulk. Main-loop service for our extension exists already (hook 0x80015A74).
Unknown (U) and needed before implementing: what 0x80001168 (heavy, calls 0x8000C224/0x8000CB28), 0x8000158C (reads a 0x158-byte block, feeds the watchdog in a loop) and 0x80001B68 (writes timing words at 0x80001BD8..) do and whether the stock firmware requires them to be undone for acquisition/display to keep running; whether the display/key code tolerates IRQ 26 activity; how to detect cable presence without entering the screen; what "normal shutdown" interacts with the controller. Starting the controller at boot would change stock behaviour for every user and is therefore not done speculatively. Proposed next step (needs the Operator's capture, no new hardware writes): UART2 trace of the stock USB screen entry/exit on the unmodified firmware is not possible (no exit); instead disassemble the three helpers above fully (offline, ~1 session) and decide the minimal subset.

## 5. `acq_plan` review (R/H)
| Item | Result |
|---|---|
| signed subtraction overflow | stock `sub` wraps modulo 2^32; the C now uses unsigned subtract + cast (no UB). Bit-exact stock result (test: INT32_MIN-1). |
| ring size/index preconditions | stock has none: size<=0 or |head-tail|>size give an index outside [0,size). `acq_ring_start` stays stock-exact; **DEV** `acq_ring_start_checked` refuses (-1). |
| single wrap | stock corrects once; documented and tested (result can remain negative / >= size). |
| 64-bit scaling | stock uses the **signed** 64-bit divide 0x800005D0 (earlier code used unsigned: fixed); `<<10` is a 64-bit shift that wraps; now int64_t with truncation toward zero; `scaled_wrapped` flags a wrap (**DEV**: flag only, result unchanged). Boundaries 2^53-1 / 2^53 tested. count*25000 cannot overflow 32 bits (count<=3000). |
| float semantics | i2f 0x800234E0 and multiply 0x8002361C (umull-based) remain stock; f2u 0x8002348C reconstructed for finite non-negative < 2^32 (truncation); negative/NaN/Inf/>=2^32 take an undecoded stock path -> returns 0 and `ok=0` (U), tested against C truncation. |
| zero divisor | stock divides by zero when n==0 or x==0; **DEV**: -1. |

## 6. Consolidated missing reference material
| Item | Expected name | Checksum known | Blocks |
|---|---|---|---|
| Donor stock image | `BKupOG_2512G-v2.0.5-III_ v10.1.1-III.bin` | SHA-256 aeed0bd06ed00f6f6e2be014ef093d136cebcf9e8962cbb1015a8b5e50f7172a; body 34ea72acf71454fb8a9170666cfd148e84dbccf53305fc79a118c25b59f6be9a | **Mandatory before programming**; `verify_stock_baseline.py` on the real file. Does not block any software work |
| R4 local update | `DSO2512G_V10_R4_local_update.zip` | none | nothing (R4.1 already integrated) |
| Upstream skysurf R05-R12 | `DSO_V914_offline_R12.zip` (+R05-R11) | none | cross-checks of V9/V10 acquisition details; not blocking |
| PC apps | `DSO2512G-APP-beta76.zip`, `Flash-Tool-v1.5.zip`, `Waveform-Creator-v1.1.zip` | none | real compatibility matrix and legacy `#WAV2` mode 2/3 semantics; not blocking `#WAV3` |
Present and checked: `DSO2512G_V10_R4_1_source_review.zip` SHA-256 0702917217056ee18e3542b20e3a8d7f743ac7fbf342e1ffcdeaa236356b2f5d; `DSO_V914_hardware_review_2026-12-14.zip` SHA-256 45b44780ad10e91ba513a9c8cb9b3fe680b9e84d00184fda48de8a60a1ad096f.

## 7. Evaluation procedure
See HW_EVALUATION_R7.md (staged, Operator-controlled; recovery arrangement section lists what is not documented).

## 8. Not advanced in R7
PE6/power management, shift-register upper bits, GC9306 A4 count, statistics routines, standalone firmware track (unchanged since R6; no speculative writes added).
