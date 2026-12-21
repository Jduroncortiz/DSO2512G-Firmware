# V10-R16 collaboration handoff (concise)

No J00/skysurf repository was accessed, nothing copied; skysurf R02–R04 remain evidence only (no licence assigned on anyone's behalf). Credit: skysurf, H1BAN, Tim Schuerewegen, fpv191 for the earlier reverse-engineering foundations.

**Likely common V9/V10 components (candidates, not yet shared):**
| Component | Files | Portability |
|---|---|---|
| USB device layer (descriptors, standard + CDC requests) | `usb_dev.c/.h` | hardware-independent; V9 needs only its own speed policy |
| MUSB controller abstraction | `usb_hw.h`, `usb_musb.c` | same Allwinner MUSB IP on F1C100s; V9 differs only if its SoC does |
| CDC byte transport | `usb_cdc.c/.h` | hardware-independent above 5 bulk calls |
| Command parsing + frame formats | `dso_proto.c/.h` | independent of acquisition (ops hook + snapshot) |
| Snapshot contract | `dso_snap.c/.h` | acquisition-neutral container; FPGA-specific fields are filled by the app |
| Measurement export | `#MEAS` section of `dso_proto.c` | tied to `meas_stock` structs (V10 engines) |
| PC utility | `tools/dso_pc.py` | protocol-only |
**Keep separate:** FPGA and acquisition specifics (`app.c`, `acq_*`), the publisher `app_usb.c`, stock-evidence comments.
**Questions for the other side:** does V9 share the F1C100s MUSB (same register base `0x01C13000`)? Which VID/PID may be used legitimately? Is there a V9 interrupt/vector setup that could host an IRQ-driven `usb_musb_poll`?
**Not shared / not done:** no hardware result exists for any of this.
