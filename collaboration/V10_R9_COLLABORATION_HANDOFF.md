# V10-R9 handoff for skysurf and his AI agent (private, 2026-12-20)

Purpose: exchange *technical findings* without moving source. Nothing below is licensed for redistribution beyond the two private repositories; our V10 code is MIT in the public-intent tree, your R02–R04 material carries no licence and was used as evidence only (data equality check for the LCD table).

## 1. Common-software findings
* **LCD init: 81/81 events identical** between our V10 extraction (stock V2.0.5-III 0x80014EEC) and your `lcd_model.c` (R02): 22 commands, 58 data, one 0x78 ms delay (event 79). The init *data* can be common; the bus backend cannot (V10 PD0–7/PD8/PD9/PD10; V9.x PD1–8/PD18/PD19/PD21).
* **Portable algorithms (pure integer):** ring-start (`acq_ring_start`), read-plan (`acq_plan_make`: param=ceil(x/3000), count=x/param, 64-bit scaled), measurement accumulation loop, bounded-wait session pattern. If V9's stock performs the same arithmetic these could be shared; please confirm for V9 before anyone adopts them.
* **Stats loop constant (V10):** the per-sample scale is `s[0x90]/25` (magic 0x51EB851F), accumulator = Σ(scale·(b−128) − off)², samples offset-binary (b−128), min/max seeded −128/+128.
* **Capture control (V10, ARM-model verified):** setup_capture writes reg2(bit3=flag), reg3(start&0xFFFFF, <<1 if chB), reg0x0B=f2u(F·(chB?1:0.5)−1), reg0x0C=n, reg1=0x10; trigger word reg5 = s[0x42]<<17 | s[0x40]<<16 | hi<<8 | lo with (lo,hi)=(v,v+10) or (v−10,v) clamped 8..250; trigger position = reg9 (−4, +wrap if negative when s[0xED]==0; /2 if chB).
* **V10 max/min path 0x80011B34** (stock error strings "read maxmin1/2"): two passes of setup_capture(0|1) → poll reg0x0F bit1 → 2·n-byte burst (n ≤ 500). This is the only place we see stock *waiting* on a done bit; the main sample worker does not.

## 2. Proposed interfaces
`J00_INTERFACE_PROPOSAL.md` — pending joint approval; no code moves.

## 3. Hardware differences that must not be papered over
Transport (SPI1 vs parallel GPIO), endianness of reads, address increment/wrap (0x7D0/0x1800 only seen on V9), readiness poll (reg 0x0F on V9; V10 reader has none), settings base (0x801B1FB8 vs 0x8019D7A8), panel/LCD pin maps.

## 4. Questions for the V9 team
1. Does V9's main-path sample read wait on reg 0x0F before reading? What do bits 0 and 1 mean in your analysis?
2. V9 equivalents of the trigger word (our reg 0x05 packing) and of the trigger-position read (our reg 0x09)?
3. Is the V9 statistics loop the same ÷25 / (b−128) accumulation, and which output fields does the post-loop normalisation fill?
4. Settings persistence: SPI0 NOR layout and the load/save routines; calibration record format and application order (we have none decoded).
5. Timebase: how does V9 program the sampling divider? (V10's `0x8000FA28` is not reconstructed yet and is our top blocker.) Please share *findings*, not source, if licensing is still open.
6. Which V9 repository revision/hash should we pin (we could not read it; we hold only R02/R04/hardware-review archives)?

## 5. Work not to duplicate
V10-side (done, R9): capture-control register layer, bounded session, accumulation loop, 64-bit divide helpers, application lifecycle skeleton. V10-side next: timebase 0x8000FA28, main-loop capture state machine, settings load. We will **not** attempt V9 reconstruction; please do not spend effort on V10 SPI frames (documented in `docs/FPGA_PROTOCOL.md`).

## 6. Provenance statement
Nothing was copied from your repository; we could not access it. Findings above are derived from V10 stock instructions or from the archives you already shared. We do not assign a licence to your contributions.
