# J00 interface proposal (V10 side) — PENDING JOINT APPROVAL

Nothing here is adopted, implemented across repositories, or a request to extract a shared library. It records which F1C100s-level pieces *could* be common and which cannot, so both teams can agree before any code moves. Evidence tags as in `J00_BASELINE.md`.

## 1. Classification of what exists on the V10 side
| Item | Class | Notes |
|---|---|---|
| F1C100s PIO / timer / PWM / UART register drivers (`f1c100s_*.c`) | **SoC-specific** | Same silicon in V9 and V10 (V9 firmware also runs on F1C100s). Candidate for sharing once V9 equivalents are compared; V10 versions use bounded polls. |
| SPI master (`f1c100s_spi.c`) | SoC-specific | Needed by V10 (FPGA on SPI1) and by both generations for SPI0 NOR flash. V9's FPGA link is **not** SPI. |
| LCD controller layer (`lcd_ctrl.c`) + init table | SoC-independent / **panel-specific** | The 81 events are identical across generations (see §4); the bus backend is board-specific. |
| LCD bus backend (`board_lcd.c`) | **Board-specific** | V10: PD0-7 data, PD8 WR, PD9 RS, PD10 CS. V9.x: PD1-8, PD18, PD19, PD21 (mask 0x2C01FE, from skysurf R02). |
| Graphics (`gfx.c`) | Portable | Own 5x7 font; independent of both boards. |
| Panel/keys (`board_panel.c`) | **Board-specific** | V10: shift chain PD17/18/19 + rows PD11/PD12. V9 differs (unverified here). |
| FPGA transport | **FPGA-transport-specific** | V10 SPI1 serial frames; V9 parallel GPIO. |
| FPGA register semantics (`acq_ctrl.c`) | **Firmware/FPGA-version-specific** | Register numbers are from V10 stock; shared names ≠ shared meaning. |
| Plan arithmetic (`acq_plan.c`), measurement accumulation (`meas_acc.c`), session logic (`acq_session.c` outside the register calls) | **Portable algorithms** | Pure integer logic; V9 can adopt them only after confirming its stock performs the same arithmetic. |
| Settings block offsets (`struct acq_cfg`) | Firmware-version-specific | V10 base 0x801B1FB8 vs V9 V1.3.0C 0x8019D7A8; layouts differ. |

## 2. FPGA link: V9 parallel GPIO vs V10 SPI1
| | V10 (S) | V9 (from skysurf R11/R12 summaries; not re-verified here) |
|---|---|---|
| Transport | SPI1, PE7-PE10 alt 4, CCR 9 | parallel GPIO bus |
| Word format | 5-byte writes `[reg&0x7F][BE32]`, reads `[reg|0x80]`+4 B BE | little-endian reads |
| Sample burst | `0x8A`, 1000-byte blocks, `20·param` µs gaps, timed delays only | 1000-byte blocks, **0x7D0** address increment, **0x1800** wrap, **reg 0x0F readiness poll** |
| Shared evidence | reg 0x03 start address, reg 0x02 command, burst port 0x0A, 1000-byte block size | same |
**Rule:** a common acquisition interface must not assume identical register addresses, frame formats, timing, readiness semantics or buffer layout. The only things the two generations are known to share are *names of roles* (start address, command, burst port) — their encodings are not proven equal.

## 3. Proposed interfaces (names only; no code is moved)
```c
/* Transport: already exists in V10 as struct fpga_ops (fpga_if.h). A V9 parallel driver would implement the same operations. */
struct fpga_ops { reg_write, reg_read, burst_begin, burst_read, burst_end, delay_us };

/* Capture backend: ONE implementation per FPGA generation; callers never see register numbers. */
struct acq_backend {
    int (*configure)(void *ctx, const struct acq_request *rq);     /* window, channels, trigger, single */
    int (*start)(void *ctx);
    int (*poll_done)(void *ctx, int *done);                        /* backend defines what "done" means; V10: reg 0x0F bit1 (I) */
    int (*trigger_pos)(void *ctx, int32_t *pos);
    int (*read)(void *ctx, unsigned ch, uint8_t *dst, uint32_t n); /* raw bytes, backend-defined interleave */
    int (*abort)(void *ctx);
};
struct acq_capture_info { seq; trig_pos; count; param; chb; valid; sample_format /* explicit, e.g. U8_OFFSET128 */; };
```
Constraints: (1) `read` returns raw device bytes plus an explicit `sample_format` — no implicit volts. (2) A capture is valid only if every transfer succeeded. (3) Timeouts belong to the caller (software bounds), not the backend. (4) `acq_session.c` is the V10 candidate for the generic layer once `acq_backend` replaces its direct `acq_ctrl` calls; today it is V10-specific and I do **not** propose extracting it yet.

## 4. The "81 LCD events match" finding, examined
Procedure: the V10 table is regenerated from the V10 stock instructions (`extract_lcd_init.py`, routine 0x80014EEC); skysurf's R02 `lcd_model.c` table was parsed and compared event-by-event (analysis only; nothing copied).
Result: **81/81 events identical** (22 commands, 58 data bytes, one 0x78 ms delay at event 79); command list FE EF 36 3A A4–A9 2A 2B F0–F5 13 34 11 29. Implications:
* The V9.14 and V10 stock firmware drive the **same display-controller initialisation** (same panel controller or controller family, same pixel format 0x3A=0x05 and MADCTL 0x36=0x28 as written by both).
* Independent extraction from two binaries by two people agrees, which is strong evidence that both tables are correct *as stock data*.
* It does **not** show the electrical bus is the same: V9 and V10 use different GPIO assignments, and the delay/WR timing of the bit-banged bus was not compared. Nor does it prove the two boards use the same panel part number or the same backlight scheme.
* Practical consequence: the table (data) can be common; the bus backend must stay per-board. Licensing note: it is stock-derived hardware data and is generated locally, not distributed in the public V10 archive.

## 5. Questions that block a firm proposal (see handoff)
V9 settings/persistence layout, whether V9 stock waits on 0x0F before reading samples on the main path, and whether V9 SPI0 NOR flash code matches ours.

Status: **proposal only — pending joint approval.** No repo migration, no shared-library extraction, no change to licences.

## R10 update (proposals, NOT jointly approved)
* `acq_timebase_word(clk, rate, chb)`: pure function, no hardware. The decimation/word ladder is V10-FPGA-specific (reg 7 encoding is a V10 fact); only the idea "rate -> divider word" could be shared, not the encoding.
* `acq_settings_*`: settings image offsets are V10 stock offsets; a V9 mapping requires skysurf's own structure map (not available here).
* Still shareable in principle: measurement accumulation (`meas_accumulate`), RMS normalisation (once reconstructed), trigger state machine (once reconstructed). Transport stays hardware-specific.
