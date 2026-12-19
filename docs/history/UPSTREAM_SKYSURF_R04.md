# Upstream integration — skysurf DSO_V914_offline_R02/R03/R04

Credit: skysurf (R02-R04 analysis, "skysurf / ChatGPT" per package), H1BAN (original RE package), Tim Schuerewegen.
Licensing: R04 contains **no licence file or notice**. Therefore no source from it is copied into this repository; it is used as *evidence* (facts: offsets, literals, call structure) and cited. Any reuse of its code requires the author's explicit permission/licence. We do not assign licences on skysurf's behalf.

## Used as evidence (not copied)
* boot0 DRAM path: 0x1a8->0xd7c (param block), 0xa58 (clock/DRAM setup -> 0x710 geometry encode, 0x664, 0x7f8, 0x924 geometry probe: 32 column matches -> 9 columns else 10; row selection analogous), 0x1ac->0x3a4 (clock), CPU literal 0x18519600 = 408,000,000 Hz (INFERRED from a literal, not measured).
* Operator-reported independent verification: 30 instruction/literal anchors and seven branch destinations match for the V10 bootloader.

## Design consequences (see shared_f1c100s/include/f1c100s_startup.h)
1. boot0 entry vs FEL entry are separate functions; under stock boot0 the app must not reprogram DRAM/PLL.
2. nominal vs detected memory kept as separate fields; detection only fills `detected_*` after a successful probe.
3. clock values carry a source tag (inferred/measured); nothing is "measured" until a timer measurement exists (hardware, Operator-controlled).
4. skysurf's `dram_model.c` is an arithmetic model, not an MMIO driver; a future MMIO driver is a separate step, built from XBoot (MIT) `sys-dram.c` style references or from Operator-authorised permission, and must return an error code; `startup_fatal()` halts on any failure — startup never continues after failed DRAM init.
5. No duplication: DRAM/FEL reconstruction stays skysurf's domain; we expose only the interface and consume his results when licensed.
No hardware execution or programming was performed.
