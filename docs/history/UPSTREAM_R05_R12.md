# Community coordination — V9 R05–R12

References: skysurf's cumulative DSO_V914_offline_R12 package and its R07/R08/R12 documentation; H1BAN's function maps; Tim Schuerewegen's MOD work. No upstream source or binaries are newly copied into this snapshot; licensing remains to be agreed.

Earlier cross-generation review: all 81 LCD init events matched V9/V10, as did 37 selected DRAM/clock anchors and 35 original startup words. These are selected static checks, not complete bootloader equivalence. R12 reports Unicorn execution of synthetic ARM fixtures on the contributor's Windows system. We have not rerun these tests in this checkpoint. The V9 fixture is not a physical driver or bootable hardware implementation.

Useful next cross-generation work:
- R07: V9 four-state power handling, short/long button events, conditional persistence and FPGA command sequence. Compare against V10; GPIO mapping and electrical roles differ. Do not infer a physical shutdown sequence from the V9 model alone.
- R11/R12: V9 parallel FPGA register access and acquisition block arithmetic. The reported 1000-byte block, 2000-address increment, 6144-address wrap and readiness bit are V9 analysis, not verified V10 behavior. Trace V10 SPI1 sample routine at 0x8000F7DC independently. Synthetic waveforms and arbitrary fixture limits are not target acquisition data.
- R13–R15 planned by skysurf: triggering, measurements/calibration and integration. Share evidence and interfaces while keeping actual board backends separate. SINGLE-offset findings already included in analysis/single_investigation/.
- H1BAN's Web App beta 76, Flash Tool and Waveform Creator are potential protocol references. Not integrated or redistributed here. No compatibility claim for V10.

V10 development priorities remain target LCD/text, UART, key labels, power management, real acquisition export and USB metadata. Physical recovery and validation are separate, operator-controlled workstreams. No simulation added to the V10 source.
