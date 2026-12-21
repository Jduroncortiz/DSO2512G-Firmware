# V10 boot chain, memory layout, MMU/cache and flash map (R19)

Evidence tags: **S** stock-verified (disassembly / Unicorn), **R** reconstructed in native code, **H** host-tested, **A** generic F1C100s documentation assumption, **I** inference, **U** unknown.
Nothing here is hardware validated. Offline verification does not establish a physical boot.

## 1. Stock boot chain
| Stage | Behaviour | Tag |
|---|---|---|
| BROM | Loads `eGON.BT0` (boot0, 0x3000 B at flash 0, sum32 checksum, word 3 = `0x5F0A6C39`) from SPI NOR into SRAM and runs it | S (existing docs), BROM detail A |
| boot0 | Initialises the 32 MiB DRAM, reads the 32-byte application header at flash `0x30000`, checks the per-unit lock block at `0x00F000` (UID-derived; mismatch fills the LCD and hangs; `lock[8]==0x5D` selects the secondary slot at `0x170000`), copies `size-0x20` bytes from header+0x20 to `0x80000000`, jumps there | S (docs) / I (boot0 not re-disassembled in R19) |
| App header | `FF*8`, `.EXE`, u32 @+0x0C (stock 3, ignored by boot0), u32 size @+0x10 (includes the 0x20 header; stock 0x9E400), `EXEC`, 8 zero bytes. **No checksum, signature or compression of the app is checked** | S |
| App entry | `0x80000000` in SVC mode. Stock startup sets all six mode stacks, clears the SCTLR V bit, copies a vector block to address 0, scatter-loads/decompresses its own RW data, runs `main` (`0x800154C0`) | S |
| Stock `main` order | CPU PLL 408 MHz (`0x80003254`) -> MMU (`0x8001D5DC`) -> PE6 (`0x8001A17C`) -> timer1 -> UART2 -> ... -> SPI0/lock block -> FPGA -> watchdog enable (`0x800047C4(0xB)`) -> LRADC init (`0x80014BC0`) -> ... | S |

Unknown handover state (U): MMU/caches, CPU PLL, watchdog and PE6 as left by boot0. The stock app reprograms the PLL, MMU and watchdog itself, so the native app does the same and assumes nothing inherited except: DRAM initialised, SVC mode, the body present at `0x80000000`, SPI/UART/LCD pins in an unspecified state that the native drivers configure explicitly.

**Reconstructable vs must be preserved.** The application image is fully reconstructable (header format verified: `make_app_image.py selftest` rebuilds the stock header + body byte-for-byte, S). boot0 (DRAM init, SPI NOR loader) and the lock block must be preserved: boot0 is unit/bootloader material not touched or reproduced; the lock block is per-unit.

## 2. Strategies
**A - native app through the stock boot chain (intermediate hardware-evaluation path).** Contract: header exactly as above; body flat, VMA == LMA == `0x80000000`, `_start` at the first word; length <= `0x140000` (primary slot, `0x30000..0x16FFFF`), word aligned; no `.data` (asserted empty), BSS zeroed by `_start`; no compression; no integrity field exists; boot0, lock block, settings, calibration and saved-image areas untouched. Tool: `v10_firmware/tools/make_app_image.py` (offline candidate, local-only, marked NOT HARDWARE VALIDATED / NOT AUTHORIZED FOR INSTALLATION). Requires: a unit whose stock boot0 and lock block are intact.

**B - independent boot chain.** Needs: BROM-compatible `eGON.BT0` header and checksum (A), early clock/PLL, DRAM controller initialisation and training parameters for this board's DRAM part (U - not extracted), SPI NOR read loader, optional lock-block policy (per-unit, unreconstructed), handoff with the same entry contract as A. Candidate reuse: independently licensed F1C100s boot/DRAM implementations may exist; **none has been reviewed for licence or provenance in R19 and none is named or copied**. Risks: brick risk (no recovery path without external programmer), DRAM parameters, lock-block behaviour. A does not depend on B.

## 3. Native startup (R)
`start.S`: mask IRQ/FIQ, set UND/ABT/IRQ/FIQ/SVC stacks, restart-key write to the watchdog (harmless when disabled, A), zero BSS, `main`. `main` returning stores its status in `startup_result` and parks (the armed watchdog then resets). Vectors: 8 `ldr pc` slots + literal pool written to physical address 0 by inline asm (stock does the same copy, S; deviation: stock slot 0 is a branch, slot 5 a NOP). Every exception handler records kind/lr in `plat_last_exception` and parks without feeding. Interrupts stay masked (the application polls; no IRQ handlers exist). Failure modes: PLL lock timeout -> `main` returns 4 before other hardware is touched; LCD/PWM failures return 2/3 as before.

Platform init order in `main` (R): watchdog restart key -> CPU clock (stock-equal writes, H via Unicorn vectors) -> vectors -> MMU table + enable -> PE6 latch assert -> timer1 -> PD/UART2 -> LCD/PWM -> FPGA init -> watchdog enable -> LRADC init -> read-only NOR/settings -> USB -> battery sampling hook wired. The acquisition loop (`app_step`) and the generator cannot run before this point: they are reached only after `v10_fpga_init`, `app_init`, and the full sequence above; generator output stays disabled by default and remote activation stays denied.

## 4. Memory layout (from the linker map, not file size)
DRAM `0x80000000..0x81FFFFFF` (32 MiB, S). Native image region is limited by choice to the first 256 KiB.

| Region | Address | Size | Note |
|---|---|---|---|
| `.text` + rodata (+ local stock-derived tables) | `0x80000000..` | 70,540 B | flat image, entry first |
| `.data` | - | 0 | linker ASSERT |
| `.bss` (g_app, g_usb, snapshots, acquisition/measurement/USB buffers, `startup_result`) | `0x80011390..0x80018C1C` | 30,860 B | zeroed by `_start` |
| alignment gap | `0x80018C1C..0x8001C000` | 13,284 B | for 16 KiB TTB alignment |
| L1 translation table `.ttb` | `0x8001C000..0x80020000` | 16 KiB | 16 KiB aligned (ASSERT) |
| **Image end** | `0x80020000` | 128 KiB total | |
| free | `0x80020000..0x8003EC00` | 125,952 B | no heap exists (no malloc) |
| exception stacks (UND/ABT/IRQ/FIQ) | `0x8003EC00..0x8003F000` | 4 x 256 B | |
| SVC stack | `0x8003F000..0x80040000` | 4 KiB | depth not measured (U) |
LCD: no DRAM framebuffer; the backend writes the panel directly. USB uses PIO FIFOs; SPI/FPGA are polled; there is no DMA. Linker ASSERTs: image <= stack base, `.data` empty, BSS word alignment, TTB 16 KiB alignment, image inside 32 MiB DRAM. No overlap with the stock regions (stock TTB `0x800A0000`, stock RW `0x8009E094..0x812088B0`, stock stacks `0x81FB5000..0x82000000`) because the native app never uses them. Boot-stage reserved DRAM beyond `0x80000000` is unknown (U); boot0's SRAM code is assumed dead after handoff (I).

## 5. MMU and cache
Stock (S, Unicorn-traced `0x8001D5DC`): flat identity map of 4096 1 MiB sections: all uncached/unbuffered (`0xC12`) except DRAM `0x80000000..0x81FFFFFF` write-through cacheable (`0xC1A`: C=1, B=0, AP=3, domain 0); TTB, domain=1, then MMU, I-cache, D-cache enabled in that order. Stock cleans/invalidates D-lines only around its DMA transfers (`0x800198EC`, `0x800199AC`, `0x8001D3A0`).
Native (R, H): `plat_mmu_table` produces the identical table (hash of all 4096 entries equals the Unicorn run). It is built and enabled by the application itself (Strategy A does not rely on inherited state, which is unknown); deviation: I+D caches are invalidated before enabling. MMIO, LCD, FPGA and USB registers lie in uncached sections; write-through DRAM needs no maintenance for PIO use. Compile option `-DV10_NO_MMU` disables it. Strategy B needs the same table plus a pre-MMU cache invalidate. Not hardware validated; stock's MMU is enabled with the CPU at 408 MHz, ours likewise.

## 6. Watchdog
S: enable `[0x01C20CB4]|=1; [0x01C20CB8]|=(0xB<<4)|1` after FPGA init; feed = write `0x14AF` to `0x01C20CB0` (callers `0x800015C4`, `0x8000EC10`, `0x8000ECC8`, `0x80015A84`, `0x8001B310`, `0x8001FE0C`); the documented 2 s software-timer feed is not re-traced. The timeout in seconds is **U** (generic table suggests ~16 s, A).
Native policy (R): `_start` writes the restart key first (the app never assumes the watchdog is off); enabled after FPGA init as in stock (deviation: interval bits cleared before set); the main loop feeds at most once per second and only while the application is not in `APP_FAULT` and shutdown has not stopped feeding; a permanent fault therefore ends in a reset rather than being masked. Feeding is not done in USB service, acquisition or interrupt context. Exceptions never feed. Long blocking sections before the enable (LCD start, FPGA init) are covered by feeds between stages. Risk: a faulted unit will reset-loop (~every timeout) - intentional, documented.

## 7. PE6 latch, LRADC, shutdown
- PE6 (mask `0x40`): stock drives it 1,0,1 at startup (`0x8001A17C`, `0x8001D6F4`), and clears it on the auto-off (`0x80019E7C`, after save/beep/delay) and low-battery (`0x8001A070`) tails. "Power hold" is **probable (I), not established (U)**. Native: data high first, then output with pull-down (stock: config then set; the unexplained low pulse is omitted). Only PE6 is written (H). Release (`plat_latch_release`) exists but is wired only with `-DV10_SHUTDOWN_ENABLE`.
- LRADC: init `[0x01C23400] = (rd & 0x00FFC082) | 0x02000261` (S, Unicorn-equal for 4 start values, H); sample `[0x01C2340C] & 0x3F`. Register meanings are A. `power.c` keeps the R18 mapping (Unicorn-equal) and adds validity gating: the first 2 samples are ignored (`valid=0`), a low reading needs 3 consecutive samples before `shutdown_req` (deviation: stock acts on one); uninitialised/invalid readings never trigger shutdown. Alternate mapping `s[0x141]!=0` (`0x80019F0C`) is not reconstructed (U).
- Lifecycle (`lifecycle.c`, H): order generator off -> acquisition stop -> USB disconnect -> LCD black + backlight off -> stop watchdog feeding -> latch release. A failing or unwired step stops the sequence and the latch is not released; manual shutdown is `UNSUPPORTED` (power-key path via PE11 reader `0x800097BC` not traced); no settings/calibration/flash are written. Default build: a shutdown request is only recorded and reported ("UNSUPPORTED: not executed"); `-DV10_SHUTDOWN_ENABLE` is an explicit opt-in and **no physical shutdown is authorised**. Note: with feeding stopped and the latch not releasing, a unit would reset - hence the opt-in.

## 8. Flash map (SPI NOR 4 MiB; native SPI0 stays read-only)
| Range | Content | Free for the app? |
|---|---|---|
| `0x000000..0x002FFF` | boot0 `eGON.BT0` | no |
| `0x003000..0x00EFFF` | unidentified | **no (U)** |
| `0x00F000` | per-unit lock block | no, never touched |
| `0x010000..0x02FFFF` | stage data (content unidentified) | no (U) |
| `0x030000..0x16FFFF` | primary app slot: header `0x30000`, body `0x30020`; **max image 0x140000** | the only app extent |
| `0x170000..0x2AFFFF` | secondary slot (selected by `lock[8]==0x5D`) / unidentified | no |
| `0x2B0000` | settings sysParm (0x159 B) | read-only, 4 KiB sector |
| `0x2B1000` | calibration (0x8E B) | read-only; never modified |
| `0x2B2000..0x2F1FFF` | unidentified | no (U) |
| `0x2F2000` | saved-image index (0x208 B) | read-only |
| `0x2F3000 + n*0x800` | saved-image slots, idx < 0xFA, to `0x2FC7FF` | read-only |
| `0x2FC800..0x3FFFFF` | filesystem/MSC regions not established | no (U) |
Erase granularity of the W25Q32JV is 4 KiB (sector); slot pitch 0x800 is smaller, so stock rewrites sectors - irrelevant to native code, which never erases or programs. Erased/unidentified regions are not assumed free.

## 9. Build separation
1. **Distributable original source** (tier 1): everything tracked in git except generated stock-derived files; `tools/check_dist.py` fails on any tracked `stock_derived/generated/`, `*.bin/*.elf/*.dis`, `app_candidate*`, `LOCAL_ONLY*`.
2. **Local reconstruction** (tier 2): `make STOCK_BODY=...` runs the hash-pinned extractions (`tools/extract_lcd_init.py`, `tools/extract_gen_rom.py`) into git-ignored `out/stock_derived/generated/`.
3. **Artifacts containing stock-derived material** (tier 3): `v10_app.bin/.elf`, and `out/LOCAL_ONLY_*/app_candidate.bin` made by `make_app_image.py` (refuses to write unless the directory name contains `LOCAL_ONLY` and `--local-stock-derived` is passed; manifest `distributable:false`). These never enter a package. R8.1 release scope unchanged.

## R20 addendum - boot0 evidence (supersedes the "unknown handover" statements above where stated)
Source: the 64 KiB boot region from the user-supplied donor archive (`DSO2512G_V10-Decompiled_BOOT_ADDRESS.zip`, `boot_original.bin`, SHA-256 `b97d66314237...e715650`). It contains per-unit data (lock block), so it was analysed locally in scratch only; nothing from it is copied into the repository, and only addresses/behaviour are recorded here. Capstone ARM decoding of the 0x3000-byte boot0 (S = read directly from these instructions):
| Handover item | Evidence | Tag |
|---|---|---|
| Load / entry address | `mov r5,#0x80000000` (0x19C); `r5` is the copy destination and the call target `blx r5` (0x36C); after the call `b .` | S |
| Copy length | size = header bytes +0x10..+0x13 (read at 0x334..0x35C); copy `size-0x20` bytes from flash `0x30020` (or `0x170020` when `lock[8]==0x5D`) with the SPI read routine 0x2418 | S |
| CPU mode / interrupts | boot0 sets UND..SVC stacks (modes 0xD2/D1/DF/D3) at entry, never changes the CPSR again: SVC, IRQ and FIQ masked at the jump | S |
| MMU / caches | the only CP15 accesses in boot0 are at 0x60-0x70 (clear SCTLR.V, read it back); nothing enables the MMU or caches. They are off at entry unless the BROM left them on (BROM not analysed) | S (boot0) / U (BROM) |
| Vectors | boot0 copies its 64-byte vector block to address 0 (or 0xFFFF0000 if V set) at 0x80-0x8C; the stock app does the same later | S |
| Watchdog | boot0 **enables the watchdog with interval 0xB** (`mov r0,#0xb; bl 0x1FE0` at 0x1B8; routine = CFG|=1, MODE|=0xB<<4, MODE|=1) and **feeds it (0x14AF) immediately before the jump** (0x2048 called at 0x368). The app therefore starts with an armed, freshly fed watchdog; the same interval 0xB is re-applied by the stock app after FPGA init | S |
| Clocks | boot0 programs CPU clock/PLL (CCU 0x01C20050/54/00 literals at 0x5D0-0x5FC) before DRAM init; the stock app reprograms PLL_CPU to 408 MHz itself (same sequence the native app uses). boot0's final CPU frequency was not extracted | S / U |
| DRAM | initialised by boot0 (DRAMC 0x01C01000 literal at 0xF2C) before the copy | S |
| SPI0 | boot0 uses SPI0 to read the flash; the controller is left initialised (state inherited; the native NOR reader re-initialises it) | S / I |
| PE6 | no PE6-specific write identified in the 0x3000 bytes by static scan (port E accessed only through generic pin routines); state at entry U | U |
| Lock block | header read at 0x1D4-0x1E0; normal path verifies `UID xor "Dso_seed"` against the 9 bytes at flash 0xF000 (mismatch: LCD fill 0xFFE0, hang at 0x2E4) | S |
| Header check | boot0 compares header bytes **+4..+11 with the literal `eGON.EXE`** (0x1E4-0x210). On equality it takes a different path that builds a lock record and calls the routine 0x2544 with flash address 0xF000 (looks like a flash program: I). Our headers (`FF FF FF FF .EXE`, identical to stock) never match; `make_app_image.py` now refuses a header with `eGON.EXE` at +4. `+0x0C`, `EXEC` and the zero tail are not read by boot0 | S (compare) / I (meaning of the path) |
| Acceptance | no checksum, signature, compression or size sanity check in the load path; size is used as read length only | S |
Consequences for the native app (R, build in this revision): `start.S` now clears SCTLR.V itself before touching vectors (boot0 does too, but the app no longer assumes it); the early feed is evidence-backed (the watchdog IS armed at entry); an application candidate is still not evidence of loader acceptance beyond this static reading - **no hardware boot has been attempted**.

### Stack and memory (R20, static estimate - not a measurement)
`make stack-check` (`tools/stack_report.py`, `-fstack-usage` + direct call graph + address-taken functions for indirect calls, 64 B assumed for libgcc/asm helpers): worst chain from `main` = 2,952 B (1,476 B direct + 1,476 B conservative indirect bound) against the 4,096 B SVC stack; `app_usb_service` 1,840 B; exception handlers use no C stack. Largest frames: `app_load_persistent` 664, `wf_rows` 640, `gen_enable` 552, `gen_disable` 544, `app_ctl_adjust` 520. No recursion detected. These are bounds from compiler frame sizes, not high-water marks; the check fails the build if the bound exceeds the stack region. Exception stacks are 256 B each; the handler only stores two words and parks.

### Watchdog policy (R20)
Stock feeds from the main loop when software timer `0x8009E858` expires (period 2,000,000 us, set at `0x80015754`), and also inside long boot/UI loops (`0x800015C4`, `0x8000EC10`, `0x8000ECC8`, `0x8001FE0C`). Native: one feed per second from the main loop; fault classes: (1) peripheral failures that do not set APP_FAULT (USB, NOR, panel) keep feeding; (2) recoverable application fault (APP_FAULT with the FPGA link verified): up to 5 bounded `app_clear_fault` attempts, 1 per second, feeding continues, 30 healthy seconds restore the budget; (3) unrecoverable (FPGA link never verified) or budget exhausted: feeding stops and the watchdog resets the unit. The seconds value of interval 0xB remains a generic-manual assumption (about 16 s, A).

### PE6 (R20)
Startup sequence (S, `0x800154C0..`): PE6 configured as output and set high (`0x8001A17C`, which also starts a 1 s timer and zeroes the idle counter), driven low (`0x8001D6F4(0)`), then timer1, UART2 and the banner, SPI0 pin init (`0x8001C9E8`, port D mode 2 + controller struct 0x01C05000), backlight PWM pin init (`0x8001AC40`, PF5 mode 4), then driven high again (`0x8001D6F4(1)`) before reading the flash header at 0xF000; backlight is set to 50 % (`0x80015208(0x32)`) only after that. Both stock shutdown tails (`0x8001A2F8`, `0x8001C400`: settings save when `s[0x134]==0`, PE6 low, backlight 0) show the same ordering in reverse. This supports "PE6 enables something that must be on before the backlight" (power hold or panel/LCD power) but does not decide between them; the electrical meaning stays U. The native startup now reproduces the stock high-low-high pulse (`-DV10_NO_PE6_PULSE` removes it), shutdown remains disabled.
