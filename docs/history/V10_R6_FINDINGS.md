# V10 R6 findings: acquisition path and USB (DSO2512G V10.1.1-III, stock V2.0.5-III)

Evidence classes (see EVIDENCE_CLASSES.md): **S** identified in stock firmware / **R** reconstructed from disassembly / **H** host-tested (software only) / **I** inference / **U** unknown / **HW** hardware-validated (none yet).
Nothing here is hardware-validated. No hardware was accessed. Address = stock V2.0.5-III body, load base 0x80000000.

## 1. Acquisition routine 0x8001747C (S, partly R/H)
Settings block base 0x801B1FB8 (`s`). No arguments; it is a periodic worker.
1. Early exit (S): clears two 0x68-byte result structs at 0x801F1230 and +0x68 and returns if `s[0]==2` (run_state 2) or halfword `s[0xE0] > s[0xE2]`.
2. Window (S): `n = s[0xE2] - s[0xE0] + 1` points (the earlier summary note "args r1/r2" was wrong: r1/r2 are those halfwords).
3. Mode `s[0xEF]==1` (S): **does not read the FPGA**. Fixed 300 points; copies existing buffers at 0x801B25C0 (+8) (0x4AE bytes) and runs the statistics routines on them. Not reconstructed.
4. Otherwise (R, H): ring start `r4 = s[0x44]-s[0x30]`, wrapped by size `s[0x10]` (clamped at 0 instead of wrapped when `s[0xED]!=0 && s[0xEE]==0`) -> `acq_ring_start`.
5. Read plan (R, H): `x = fix((float)n * *(float*)&s[0xE4])` (soft-float, truncating; the multiply is 0x8002361C, confirmed umull-based fmul); `param = ceil(x/3000)`; `count = x/param` (<=3000 points per read); `[0x8009E350+0x10]=count`, `+0x14 = count*25000/n`, `+0x18 = s[0xD0]` (64-bit) if count<=1024 else `((s[0xD0]/param)<<10)/count`. -> `acq_plan_make`. Stock performs no zero check (x==0 divides by zero); ours rejects it.
6. Read (S): `0x8000F7DC(dst=0x801EDB80, start=r4, count, flag=0, param)`; if `s[2]==1` (ch B enabled) a second call `(dst=0x801EF6D8, r4, [0x8009E350+0x10], flag=1, param)` when `s[0x78]!=0`. The buffers are 0x1B58 (7000) bytes apart.
7. Post-processing (S): per channel the 0x4AE-byte settings/calibration images at 0x801B25C0 / 0x801B2A76 are copied to the stack and the statistics routines 0x80006AD4 (A and B variants 0x800066C8, 0x800061AC) are called on the sample buffer, then repeated when `s[0x78]` / `s[0xB8]` mask bit 0x1808 is set.

## 2. ADC encoding and ordering (S for the software view, U for the physical view)
- Statistics routine 0x80006AD4 treats each sample byte as **unsigned offset-binary, `value - 128`** (min/max seeded at -128/+128, sum and sum-of-squares over `b-128`). So the buffers hold 8-bit offset-binary samples with 128 as zero.  (S, from code; not measured; HW: none.)
- Channel order: first read (flag 0) -> buffer 0x801EDB80, second read (flag 1) -> 0x801EF6D8. With ch B enabled the sample reader addresses `start<<1` and sets reg 0x02 bit 3 only for flag 0. Which physical ADC/BNC each corresponds to, whether samples are interleaved in FPGA memory, and the trigger position are **unknown** (U). No volts/division mapping is claimed: 8-bit nominal resolution says nothing about BNC voltage without the calibration records.
- Compared with V9 (skysurf): 1000-byte blocks, reg 0x03 address and reg 0x02 command are carried over; **not found** in V10: 0x7D0 increment, 0x1800 wrap, reg 0x0F readiness poll. V10 inserts only timed delays (see 0x8000F7DC). Freshness/completion semantics: nothing in 0x8001747C waits for a done flag; the caller cadence plus run_state decide. Freshness is therefore **not provable** from the stock code seen so far.

## 3. USB findings (S)
- Full-speed descriptor mismatch confirmed: CDC config 0x8009E400 (0x4B bytes) ends with two bulk endpoints (0x81, 0x01) with wMaxPacketSize 0x0200 at 0x8009E441 and 0x8009E448 (offset-aligned bytes: `07 05 81 02 00 02` at 0x8009E43D, `07 05 01 02 00 02` at 0x8009E444). MSC config 0x8009E7F0 has the same at 0x8009E802/0x8009E809, other config 0x8009E65B. The ISR sets the controller max-packet table 0x8009E5B0+4*ep to 0x200 (HS) or 0x40 (FS) -- so the controller is right but the descriptor is not.
- The RW data holding these descriptors is stored compressed in the image and expanded at startup, so a static patch needs a recompressed stream; the safer route is a run-time fix from the extension: when the max-packet table says FS (0x40), write `40 00` to the 4 wMaxPacketSize pairs above (RAM only). **Designed, not implemented**: it needs the exact moment the speed is known (bus reset path 0x80020524 is already hooked) and cannot be validated without the host enumerating a real unit.
- CDC during normal acquisition: stock USB screen (0x8001FD94-0x8001FE10) is a modal loop that stops acquisition and leaves via watchdog reset. A non-modal CDC would need the controller brought up from the main-loop hook 0x80015A74 without entering that screen. Not implemented (needs controller/ISR state analysis first).
- `#WAV2` modes 2/3: the V10 raw path above supplies 8-bit offset-binary samples (<=3000/read), not V9 structures. Proposal: a **versioned V10 export** (`#WAV3,1`), header = {magic, version, run_state, chB-enable, count, param, chA/chB sample pointers' sequence number} + raw bytes; it must report `ENC=OFFSET128`, and no volts. Not implemented (no freshness counter evidenced; a sequence number would have to be ours: increment at each completed 0x8001747C call from our hook).

## 4. Remaining blockers
Stat routines/mode-1 path unreconstructed; physical ADC mapping; FPGA register 0x16 / 0x02-bit semantics; trigger position; descriptors (runtime fix); CDC during acquisition; PE6/power, shift-chain upper bits and GC9306 A4 count were **not advanced** in this pass; donor image and PC apps still missing.

## 5. Proposed incremental hardware-validation procedure (NOT executed; Operator-controlled)
Stage 0 (no device): verify donor SHA-256 `aeed0bd0...`, run `tools/verify_stock_baseline.py`; no write.
Stage 1 flash identification only: external programmer, read JEDEC ID, power from the programmer's supply rules; record ID; no erase/write.
Stage 2 verified read: two independent full reads of the W25Q32JV must compare byte-identical; hash both; this is *backup*, not proof of recoverability.
Stage 3 restoration rehearsal on a spare/expendable flash (or the unit only after Operator authorization): program the stock backup, read back, compare. Only then is recovery demonstrated.
Stage 4 (explicit authorization) program candidate, read back and compare hashes before power-up. Stage 5: boot only; observe UART2 and LCD banner; no USB. Stage 6: USB enumeration at FS only, `#KEY` still denied. Stage 7: read-only `#WAV2,1`, compare against screen. Stage 8: any raw export claims need scope captures against a known signal source. Roll back to the stock image via the programmer after each failure; do not rely on secondary-slot/selector-clear.
