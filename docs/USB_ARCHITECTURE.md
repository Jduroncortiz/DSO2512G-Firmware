# USB architecture (stock and extension)

**NOT PHYSICALLY VALIDATED.** Tags: S stock-binary, R reconstructed, H host-tested, I inference, U unknown. Addresses are V2.0.5-III runtime addresses (body loaded at 0x80000000). Detailed audits: `docs/history/USB_AUDIT.md`, `V10_R7_REPORT.md`, `V10_R8_REPORT.md`, `CDC_LIVE_REVIEW_R8_1.md`.

## Stock architecture (S)
* Controller: Allwinner MUSB-style device block at 0x01C13000; IRQ 26 (INTC enable register 0x01C20420, bit 26). `usb_set_mode` (0x8001FE88) stores the mode byte (1 HID, 2 CDC-ACM, 3 UVC, 4 MSC), brings up clocks/PHY/endpoints, registers the IRQ, sets HSEN and SOFTCONN last.
* ISR (0x800204A8): reset, suspend/disconnect (state `active`=0), EP0 (call at 0x800205C8 to the handler 0x800201D8) and bulk. After reset it reads POWER bit 4 (leaf 0x8000430C: 3 = high speed, 2 = full) and stores the endpoint max-packet table at 0x8009E5B0+4·ep (0x200 or 0x40).
* The **only** callers of `usb_set_mode` are the USB-connect screen loop and a helper from the update UI, both requesting MSC (mode 4).
* The USB-connect screen (0x8001FD7C) is a modal loop with no exit: it draws "-- usb connect --", runs FAT bring-up, exports stored records, sets disk geometry, selects the mode, and loops servicing keys and the watchdog. Acquisition and display are not serviced; leaving is by watchdog reset.
* Entered by a **tail branch** at 0x80018D7C from the key dispatcher (single caller 0x800056C4), pushing no frame (`sub sp,#8`).

## What the extension changes
| Change | Mechanism | Tag |
|---|---|---|
| Select CDC instead of MSC | `bl usb_set_mode` call sites 0x8001FDE4/0x8001FE3C → `gen3_usb_select_mode` (4→2) | R/H |
| RX path | ISR call site 0x80020698 (stock CDC echo) → `gen3_usb_rx_isr`: bytes into a 512-B ring | R/H |
| TX path | Main-loop service: one packet per call, only when TXPKTRDY is clear, USB IRQ masked while touching INDEX/CSR; ZLP deferred; no waiting on the host | R/H |
| Service context | Main-loop hook 0x80015A74 and the USB-screen loop's key call | R/H |
| Descriptor sync | EP0 hook (0x800205C8) rewrites the five RAM bulk endpoint descriptors to live speed (FS 64 / HS 512), refusing and counting if any site differs | S/R/H |
| Bus-reset state | Hook at 0x80020524 clears `[0x8009E591]` (stock never does outside `usb_set_mode`) so the max-packet table is recomputed after HS↔FS | S/R/H |
| Connection epochs | Increment on bus reset, link change, mode selection; clears rings, partial line, reply, WAV state, queued keys, pending LIVE request | R/H |
| Non-modal CDC | Entry trampoline saves caller `lr` and `settings[0x134]`; loop back-edge (0x8001FE10) calls `gen3_screen_exit_check()`; when it requests exit it restores `settings[0x134]`, does `add sp,#8; bx lr` to the saved caller | S/R/H |
| Acquisition snapshot | Hooks at the two `bleq 0x8001747C` sites (0x8001589C, 0x80015A38) copy the stock buffers after the worker returns | R/H |
| Key injection | `bl take_key_event` call sites 0x8000E72C, 0x800157B0, 0x8001FDFC → `gen3_take_key` (all keys denied by default) | R/H |

## Full Speed vs High Speed
The stock CDC/MSC/class-0x0E configuration blobs state bulk wMaxPacketSize 512 unconditionally (**S**); correct only for HS. The extension corrects the RAM copies at run time. HID interrupt endpoints (0x200) and the CDC notification endpoint are untouched. Which hosts negotiate FS vs HS on a real unit and whether the timing of the POWER-bit read after reset is always valid: **U**.

## Modal vs non-modal
* Modal (default, stock-like): `#WAV3,1` can only return the last snapshot taken before the screen opened (`LIVE=0`).
* Non-modal (`#MODE,LIVE`): the screen function returns to its caller; the main loop runs with mode byte 2 and IRQ 26 still owned by the stock ISR. `settings[0x134]` (set by the stock screen, which suppresses sysParm flash saves) is restored to its entry value so the stock settings-saving works again; for the same reason `#MODE,MSC` is refused while LIVE.
* Exactly one stock path reaches the screen function (**S**: scan of every instruction and literal). If reached any other way the exit check returns 0 (defence in depth, **H**).
* Hardware-only unknowns (**U**): UI repaint, CDC link survival, acquisition resume, power-off while LIVE, settings persistence.

## Connection and disconnection
Cable removal or bus reset: `active`=0 / epoch change; the main loop continues; the next connection starts clean. A disconnect while LIVE keeps LIVE (the main loop is already running). Re-entering the stock screen ends LIVE and makes MSC selectable again.

## Stock mass storage compatibility
`#MODE,MSC` or the key fallback (a key pressed in the USB screen after 20,000 idle polls with no CDC byte ever received) selects stock mode 4. The poll count is not a time (**U**: calibrate on hardware).

## Known FAT formatting behaviour (S)
Every entry to the stock USB screen calls `0x80001168`, which brings up drive "0:" and **formats the internal FAT volume if mounting fails**; on final failure it locks up with "Please restart". The extension does not change this. A future direct CDC entry should skip the FAT/export/geometry helpers (none is needed for CDC).
