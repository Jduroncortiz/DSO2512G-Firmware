# V10 native firmware — staged physical evaluation plan (R25)

**NOT HARDWARE VALIDATED — NOT AUTHORIZED FOR INSTALLATION.** This is a planning document. Nothing in it authorizes any physical operation, flash read/erase/program, installation or boot attempt; every stage below needs the Operator's separate explicit decision. No full-flash image and no programmer script exist or are provided. Target: DSO2512G, PCB V10.1.1-III, Allwinner F1C100s, stock firmware V2.0.5-III, W25Q32JVSIQ (4 MiB) flash. Baseline recovery procedures are the existing R8.1 documents (`docs/recovery/*`); they are not replaced by an unverified programmer workflow.

## 0. What is being evaluated
Local candidate `app_candidate.bin` (application-level image: 32-byte `.EXE` header + flat body for flash `0x30000`), built by `tools/make_eval_candidate.py` (see `BUILD.md`). Sizes/hashes: `docs/V10_R25_REPORT.md` section 11 and `BUILD_MANIFEST.json` in the local evaluation directory. The candidate is a **native replacement of the application body only**; boot0, the per-unit lock block (`0x00F000`), settings (`0x2B0000`), calibration (`0x2B1000`) and saved-image area are not part of it and are never written by native code (SPI0 is read-only, `tools/audit_ro.py`).

## 1. Boot contract and image extent (review result, evidence tags as `V10_BOOT_AND_MEMORY_LAYOUT.md`)
| Item | Evidence | Status |
|---|---|---|
| Boot0 application entry: header at flash `0x30000`; boot0 copies `size-0x20` bytes from `0x30020` to `0x80000000` and jumps (`blx r5`); secondary slot `0x170000` only if `lock[8]==0x5D` | S (boot0 static analysis of the donor boot region, local only) | consistent with the candidate; no hardware confirmation |
| Header interpretation: `FF*8`, `.EXE`, u32 `+0x0C` (ignored), size at `+0x10` (includes the header), `EXEC`, 8 zeros; no checksum/signature/compression | S | candidate header produced by `make_app_image.py`, byte-for-byte equal in structure to the stock header (selftest); `eGON.EXE` at +4..+11 (the boot0 lock-block *programming* path) is refused by the tool and is not present in the candidate |
| Body placement: flat, VMA=LMA=`0x80000000`, `_start` first word, `.data` empty (linker ASSERT) | R, linker map | checked by the image tool against the ELF symbols |
| Processor mode / interrupts at entry: SVC, IRQ/FIQ masked | S (boot0 never changes CPSR) | `start.S` masks IRQ/FIQ and sets all mode stacks itself |
| MMU/caches at entry: off unless the BROM left them on | S (boot0) / U (BROM) | native enables its own stock-equal MMU table; caches invalidated before enable |
| Watchdog handover: boot0 enables it (interval `0xB`) and feeds it just before the jump | S | native writes the restart key at entry; enables after FPGA init as stock; timeout in seconds **U** |
| DRAM: initialised by boot0 (32 MiB, `0x80000000..0x81FFFFFF`) | S | assumed; no native DRAM init |
| Stack init: native sets UND/ABT/IRQ/FIQ (256 B each) and SVC (4 KiB) stacks at `0x8003EC00..0x80040000` | R | static bound only (section 3); measured high-water mark **not available** |
| Exception vectors: copied to address 0 by the application (stock does the same); exceptions park **without** feeding the watchdog | R, S | |
| PE6: stock drives 1,0,1 during startup; native reproduces the sequence (data high, release, assert) | S/R | **electrical meaning of PE6 and of the low pulse remains unverified** ("power hold" is probable, not established); native never releases it afterwards |
| Peripheral init order (native): watchdog key → clock/PLL → vectors → MMU → PE6 → timer1 → UART2 → LCD → PWM backlight → FPGA SPI1 + link test → watchdog enable → LRADC → read-only SPI0 settings/calibration → USB → main loop | R (stock-order derived) | |
| Image extent: header + body must fit the primary slot (`0x30000..0x16FFFF`, max `0x140000` bytes). The image occupies 95,368 bytes (candidate at this revision), i.e. flash `0x30000..0x46A87`, which touches **23 erase sectors of 4 KiB** (`0x30000..0x46FFF`). This is far below the slot limit; the stock image is `0x9E400` bytes, so the region beyond the native image **is not claimed to be free**: it keeps the stock bytes unless a later stage explicitly decides otherwise; erased/unidentified regions are never assumed available for expansion | S (flash map) | |
Not established offline: that boot0 accepts the image (no hardware boot has ever been attempted), BROM-handover state, CPU frequency at entry, PE6 role, watchdog seconds.

## 2. Startup observability (first-boot, USB-independent)
Three independent channels, all bounded (no waits for a reader):
1. **UART2** (115200 8N1, transmit only; pins already used by the stock firmware, `docs/history/UART_DIAGNOSTICS.md`): one line per milestone `MS <NAME>`; an initial `MS CATCHUP 0x0000000F` summarises the milestones reached before UART2 existed (ENTRY, CLOCK, MMU, MEM = bits 0..3). Fault lines: `FAIL LCD`, `FAIL PWM`, `FAIL NOR INIT`, `FAULT err=0x…`, `USB INACTIVE`. Key events: `KEY 0x…`; power key: `PWRKEY SHORT` / `PWRKEY LONG (request only)`.
2. **LCD**: after panel init the bottom line shows `BOOT 0xHHHH` (the milestone mask) until the first capture completes; the waveform/status views follow.
3. **USB** (only if enumeration works): `#STATUS ... BOOT=<mask>`, `tools/dso_pc.py boot`.
Mask bits: ENTRY 0, CLOCK 1, MMU 2, MEM 3, LCD 4, FPGA_XPORT 5, FPGA_LINK 6, FE_READY 7, ACQ_READY 8, USB 9, LOOP 10, FAULT 11, USB_FAIL 12, NOR_FAIL 13. The DIAG configuration (`make OUT=out/diag EXTRA_CFLAGS=-DV10_DIAG`, banner `…R25 DIAG BUILD…`) adds `D CAP/D LASTERR/D PHASE` UART lines; same source baseline, no control-flow change. A milestone is evidence of progress, never of correctness. **Expected normal UART sequence** (if everything works): `MS CATCHUP 0x0000000F`, banner, `MS LCD`, `MS FPGA_XPORT`, `MS FPGA_LINK`, `FPGA LINK OK`, [`MS NOR_FAIL`], `MS USB` + `USB CDC READY (UNVALIDATED)` or `MS USB_FAIL`, `MS LOOP`, `MS FE_READY`, `MS ACQ_READY`.
Early returns (`FAIL LCD/PWM`, clock lock timeout, timer fault) park the CPU without feeding the boot0-armed watchdog, so a reset after the (unknown) timeout is expected: the repeating `MS CATCHUP` line then shows how far each boot got. A reset loop is **deliberate and visible**.

## 3. Resource summary
See `docs/V10_R25_REPORT.md` section 9 (linker-map based). Static stack bound 3056 B (default and DIAG) of 4096 B (estimate with assumptions; indirect calls bounded conservatively; **no measured high-water mark exists**).

## 4. Fault containment (offline-established vs not)
Documented in `docs/V10_R25_REPORT.md` section 7. Key rules: USB failure never blocks local operation; failed hardware configuration clears measurement validity and never shows data as live; a failed capture cannot replace a published snapshot; RAM restoration after a failed settings transaction is **not** hardware rollback; the watchdog recovery budget is 5 attempts (1 per second) and then feeding stops (reset).

## 5. Stages (each needs a separate explicit Operator authorization; stop at any failed gate)
### HW1 — Non-destructive backup (no erase, no program)
Follow `docs/recovery/OPERATOR_SESSION1_NONDESTRUCTIVE.md` and `HW_RECOVERY_ARRANGEMENT_REFERENCE.md` unchanged: established clip/wiring with the F1C100s held in reset through 1 kΩ, flash powered from the instrument supply while POWER is held; **identify ×5** (EF 4016 every time); **three independent full-chip reads** (the third after complete de-energising), SHA-256 of all three equal (`tools/compare_flash_reads.py`, `certutil` as independent check), baseline validation OK; keep `read1.bin`, the report and the log in two places. Never touch the clip while energised. Gate: `RESULT: READY (verified backup)`. Do not power the instrument normally between reads (normal operation can rewrite settings/records).
### HW2 — Programmer and recovery qualification (all destructive steps separately authorized)
Required evidence before any in-circuit write is considered: (a) the actual programmer, driver and software configuration programs a **spare blank W25Q32JV** and reads it back identical (whole-chip SHA-256); (b) the chosen tool demonstrably erases and programs **only addressed 4 KiB sectors** and verifies them (AsProgrammer 2.1.2 selective sector operations are **not established**: only "Erase IC"/whole-chip documented — `PROGRAMMER_CAPABILITY_R8_1.md`; flashrom with a layout is provisional); (c) a full restoration of the verified backup onto the spare chip, then (separately) rehearsed on the instrument with an inert change, restoring bit-exact; (d) the recovery path (restoring `read1.bin` application region `0x30000..` or the whole chip) works from a cold start. No stage of HW3–HW5 may start before (a)–(d) pass.
### HW3 — Modified-stock (frozen R8.1) evaluation
Use the frozen R8.1 candidate set and its operator sequence (`docs/recovery/OPERATOR_STAGES_R8_1.md`, `manifests/r8_1`) exactly as frozen; **do not regenerate or modify R8.1**. Purpose: establish the instrument/programmer chain with an already-prepared image (functional baseline, USB behaviour, restoration), independent of the native firmware.
### HW4 — Native application first boot (planning only; no installation is authorized here)
Prerequisites: HW1 backup verified in two places; HW2 (a)–(d) passed; UART2 receiver attached and logging; stage-specific written authorization naming the exact image hash. Observation sequence: power on → record UART2 from power-up (expect the section 2 sequence), LCD `BOOT 0x…` line, backlight, keys (`KEY` lines), then USB enumeration attempt (host log of the VID/PID `0x0483:0x5740`, which is ST's and unresolved for distribution). **Stop conditions** (cut power, do not iterate): no UART text; any reset loop (≥3 identical `MS CATCHUP` blocks); `FAIL …` before `MS FPGA_LINK`; display anomaly or backlight off with no UART; unexpected heating/current; unit powers itself off; any unexpected USB/host behaviour. **Recovery decision points**: after any stop condition decide (Operator) between (i) re-flash the application region from the verified backup using the HW2-qualified tool, (ii) whole-chip restoration, (iii) spare-chip swap. The native image never rewrites boot0, lock block, settings or calibration, so the expected restoration scope is the application region only — **to be confirmed by a post-boot full read compared with the backup outside the application sectors**.
### HW5 — Functional characterization (only after HW4 succeeded; one item at a time, record and compare with stock where possible)
Priority order and what each needs. **Reference equipment is not assumed to exist**: the Operator records what is actually available; a measurement that needs a missing instrument is deferred. The instrument's own signal generator is not a reference.
| # | Item | Test signal / reference | Pass criterion (to be agreed before the test) |
|---|---|---|---|
| 1 | Display and physical controls | none; `docs/V10_PHYSICAL_KEY_OBSERVATIONS.md` | every button code recorded; no stuck states |
| 2 | FPGA communication | none (link test result) | `MS FPGA_LINK`, repeatable |
| 3 | Normal acquisition | stable DC levels (reference DMM/source) and a low-frequency periodic signal (source of known frequency) | codes track the applied level monotonically; capture validity flags behave |
| 4 | Triggering | periodic signal, edge/slope/level/sweep modes | stable display, `RETAINED/LIVE` flags correct |
| 5 | RUN/STOP/SINGLE | periodic + one-shot event | STOP retains; SINGLE completes once; no hidden re-acquisition |
| 6 | Voltage-range switching | DC levels across ranges | each step re-applies the front end and recaptures; **settling**: record codes vs time after each step |
| 7 | Coupling | AC+DC signal | AC removes DC; **relay settling vs time** recorded |
| 8 | Relay settling / gain changes / FPGA measurement stabilisation | step sequences with a stable input and timestamps from the UART/USB stream | measured discard count/delay per step type (no firmware delay is added before this evidence exists) |
| 9 | Measurement accuracy | DMM-referenced DC and calibrated AC where available; native values are **nominal, ADC-input-referred, calibration unverified** | quantified error bands, not assumed |
| 10 | Roll | slow signal (long timebases) | continuous update; no raw export |
| 11 | Fast-timebase interpolation | repetitive fast signal | display plausible; `INTERP`/`INTERPRAW` rules hold |
| 12 | AUTO | various signals | stages complete or fail cleanly; local only |
| 13 | Zoom (incl. window indicator) | periodic signal | second view consistent with main; indicator edges plausible |
| 14 | USB enumeration | host OS log, VID/PID | enumerates as CDC; no claim of compatibility with other PC software |
| 15 | USB waveform export | `dso_pc.py wav3/wav2` on a real unit | length/mask consistent; CSV matches screen |
| 16 | Frequency-counter interpretation | source of known frequency | determine unit/reference clock of `#FREQ?` raw values (open question) |
| 17 | Saved-record browsing | images saved earlier **by the stock firmware** | `#REC` reads, rejects malformed, never writes (confirm by a flash read before/after) |
| 18 | Battery and power key | supply/battery state; PE11 presses | bar vs LRADC; long press shows request banner, **unit stays on** |
| 19 | Signal generator (**separate authorization**, output into a safe load/instrument) | external scope/DMM | disabled at start; local enable only; waveform types as stock |
Each stage ends with a full-chip read compared with the backup (outside the application region it must be unchanged) before the next stage.
