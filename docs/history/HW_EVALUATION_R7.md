# Operator-controlled hardware evaluation procedure for the R7 modified-stock USB candidate

**Nothing below has been executed. No physical programming or destructive operation is authorized by this document; every step that touches the instrument needs the Operator's separate decision.** Evidence: all firmware behaviour is H at best; HW = none.

## A. Recovery arrangement (established operator procedure, recovered in R8 from the original project conversation)
Operator-reported evidence (class: historical operator evidence; I have not independently verified any of it, and no file or hash from those reads was available to me):
- Hardware: DSO2512G PCB V10.1.1-III, stock V2.0.5-III, F1C100s, W25Q32JVSIQ flash, CH341B programmer, AsProgrammer v2.1.2, SOIC-8 clip.
- Wiring (CH341B 25-SPI header -> flash pin): 1->1 CS, 2->2 MISO, 4->4 GND, 5->5 MOSI, 6->6 CLK. Programmer pins 3, 7, 8 remain disconnected.
- Power: flash VCC comes from the oscilloscope's internal supply, **not** from the programmer. Holding the oscilloscope POWER button maintains the native flash supply (measured 3.300 V).
- F1C100s RESET terminal A (previously traced to pin 70) is connected through a 1 kOhm resistor to GND, holding the processor in reset so it does not contend on the SPI bus.
- Identification results: ID(9F) EF4016, ID(90) EF15, ID(AB) 15, ID(15) 6060.
- Historical full reads: repeatable reads were reported by the operator; individual checksum values are withheld from this public package (they identify one unit flash content). Not claimed: SHA-256 equality, a verified backup, programming, or restoration.
This supersedes the generic programmer-powered advice in recovery/OPERATOR_PROGRAMMING_PROCEDURE.md section 2 (which was a recommendation, not the established arrangement). Do not substitute programmer power for flash VCC.
Open points that remain physical (not needed from the operator again as wiring, but to be observed on the next session): whether the POWER button must be held for the whole read or write (the write duration is much longer than a read), and whether the 1 kOhm reset hold survives a long erase/program cycle; neither is known (U).
Distinguish five things, each separately claimed: **(1) flash identification** (the four ID reads above: achieved historically); **(2) verified backup** (>=2 full reads with identical SHA-256 stored with the files: not yet established); **(3) spare-chip programming** (program+read back a spare W25Q32JV with the same programmer/software: proves the tool chain only); **(4) actual in-circuit programming** of the unit; **(5) demonstrated restoration** (stock image written to the actual unit with this arrangement, read back x3 identical, unit boots stock). Only (5) permits the next stage. A limited rehearsal is discussed in section D.
External SPI programming is the only recovery path considered usable; secondary-slot / selector-clear / FEL shortcuts must not be relied on.

## B. Stages (stop at the first failure; each stage is a separate Operator decision)
0. **Software, no device**: run `verify_stock_baseline.py` against the real donor image (mandatory), `verify_gen3_patch.py`, host tests (commands in V10_R7_REPORT.md). Compare candidate SHA-256 to fe554c7e...ab77.
1. **Backup**: two independent full reads of the unit's flash with the Section A arrangement; identical SHA-256; compare with the donor and with R1 in the reference areas; the 0xF000 lock block and 0x2B1000 calibration are never edited.
2. **Restoration rehearsal** (V1 then V2): restore the known-good stock image, read back x3 identical to the file, power on, confirm the stock firmware boots and the instrument works. Without V2 do not continue.
3. **Build the programmable image** (Operator-side, a deliberate separate decision; the R7 file is an app-region image only): place the candidate app image exactly where the stock one sits, no other region changed; read back x3 == intended file before first power.
4. **Boot only**: no USB cable. UART2 (115200, receive-only, if available) and LCD: stock banner and normal operation; keys, traces, AUTO unchanged. Any difference -> Section C.
5. **USB at full speed**: open the stock USB screen on the instrument, connect to a host. Record the enumeration with a USB protocol analyzer or OS descriptor dump: expected FS config descriptor with bulk wMaxPacketSize 64 for the CDC endpoints; device enumerates as CDC. Repeat unplug/replug and host-initiated resets ~10 times; each time MPS must be 64 at FS (and 512 if a HS host is used). Failure to enumerate = failed.
6. `#VER` -> `#OK,V2.0.5-III G3-USB-0.2 EXPERIMENTAL`; `#KEY` must answer `#ERR,DENIED` (remote keys stay off); `#WAV2,1` read-only.
7. `#WAV3,1`: expected on the stock USB screen: `#OK,WAV3,1,...LIVE=0...` with the last snapshot or `#ERR,UNAVAILABLE,<reason>`; REF/EXP behave as specified; no hang; bytes decode as hex of LEN bytes. Compare shape (not volts) with what the screen showed before entering the USB screen, using a stable known source.
8. Only afterwards, and only with new evidence: scope-based checks of any scaling, channel mapping, sample rate or trigger claims (all currently U).
9. Non-modal CDC is not part of this candidate (blocker in the R7 report).

## D. Limited restoration rehearsal (proposal, not authorized)
The W25Q32JV erases in 4 KiB sectors (and 32/64 KiB blocks), so a rehearsal need not touch unrelated regions: (i) read the whole chip twice and keep the files (verified backup); (ii) pick one 4 KiB sector inside the application body that the candidate changes (for R8, the first changed range reported by the image builder, not boot, 0xF000 lock block, 0x2B0000 sysParm or 0x2B1000 calibration); (iii) erase only that sector, write back the original bytes, read the whole chip and require identical SHA-256 to the backup; (iv) then program the candidate's changed sectors only. This tests the real arrangement, including supply hold and reset hold, with a bounded blast radius, and gives a partial answer to (5) for sectors only; a full restore of the application region is still the proper evidence of (5). Each erase or write needs the Operator's separate authorization.

## C. On any failure
Do not retry blindly. Power off, restore the stock image via the external programmer (read back x3), record what was seen (UART2 text, LCD, host logs). Never use the secondary slot, selector clear or any FEL shortcut as a fallback.
