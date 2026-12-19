# Canonical recovery arrangement (DSO2512G V10.1.1-III)
Single source of truth is section A of community_release/HW_EVALUATION_R7.md; copy below is the same text as of R8 (update both together).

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

