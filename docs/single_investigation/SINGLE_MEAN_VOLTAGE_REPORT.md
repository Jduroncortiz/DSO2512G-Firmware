# SINGLE acquisition / mean-voltage reference — static analysis report
Hypothesis credit: **skysurf**. Upstream firmware analysis and function names: **H1BAN**. Offline binary analysis only; **no hardware evidence, no fix verified, no firmware modified.**
Inputs: stock V1.3.0C PCB915 (V9 family) and stock V2.0.5-III (V10). skysurf's `DSO_RE_contribution.zip` was **not available to me** (not found among uploaded files) and MOD V9B6 binaries were not supplied; both still to be incorporated.

## Verified in the binaries (S = instruction words asserted by `binary_regression_test.py`)
1. Same struct, two bases: sysParm @0x8019D7A8 (V9) / 0x801B1FB8 (V10); offsets identical in both for the fields below (checked per access).
2. **Two offset pairs per channel block**: "live" `+0x58` (block A) / `+0x98` (block B), written only by the offset-recomputation routine (V9 0x80006D30 / V10 0x800070F8); and "latched" `+0x80` / `+0xC0`.
3. **Measurement reference selector** (amplitude/mean body V9 0x80006710 / V10 0x80006AD8, byte-identical selector code): `sysParm[0]==0` → latched pair; non-zero → live pair.
4. **Writers of the latched pair** — V9: one site (0x80012798/0x800127A0, branch in panel handler 0x80012658, taken on the RUN/STOP toggle when the new state is 0). V10: two sites — the same STOP site (0x8001366C/0x80013674) **and SINGLE entry (0x800136F0/F4/F8)**. V9 SINGLE entry (0x800127B4…0x80012850) has no such store (asserted).
5. State byte sysParm[0]: RUN/STOP toggles 0↔1; SINGLE entry writes 2 (V9 0x800127C4, V10 0x800136A4); trigger completion writes 2→0 (V9 0x80019B54 in state machine 0x800198A0, V10 0x8001B5A8 in 0x8001B314).
6. In both versions SINGLE entry then calls the offset recomputation (V9 0x8001284C, V10 0x80013738) — after the V10 snapshot.
7. V10 takes the snapshot from values loaded at **function entry** (0x80013560, 0x80013578–80) not re-read at that point.

## Consequence (inference, I)
After a SINGLE capture completes (state 2→0) the measurement reads the **latched** pair. V10: latched = live values at SINGLE entry. V9: latched = whatever the last STOP press (or startup) stored, so a vertical-position/offset change since then leaves a **stale reference** for SINGLE measurements, while NORMAL (state 1) reads live values. This is consistent with skysurf's hypothesis and with V10 being a correction, but intent is not provable from code; a side effect or other purpose of the V10 change is not excluded. Not examined: where the measurement result is consumed/displayed, ADC/calibration offset terms (0x90/0x4C/0xBC/0x7C words read next to the pair), capture-buffer replacement, trigger-position handling, and whether the V9.14 symptom (mean offset) matches this mechanism numerically.

## Candidate patch location (NOT applied, NOT validated)
V9 SINGLE entry after `str r7,[r4,#0xC8]` (0x8001280C): add `ldrd r0,[r4,#0x58]; strd r0,[r4,#0x80]; ldrd r0,[r4,#0x98]; strd r0,[r4,#0xC0]` (the same four words exist at 0x80012794–0x800127A0). No free space in place: needs a trampoline/code cave (registers r0,r1 are scratch there; check against live ranges). Equivalent entry-time vs current-time semantics differ (see 7).

## Reproduce
`python3 -I binary_regression_test.py V1.3.0C_BODY.bin V2.0.5_BODY.bin` (bodies = image minus 0x20 header) · `offset_pair_xref.py BODY BASE OFFS` lists all readers/writers (heuristic base tracking) · C model: `acq_single_reconstruction.c`, `sysparm_acq_partial.h`.
Suggested hardware test (Operator): vary vertical position between STOP and SINGLE, compare mean readout in SINGLE vs NORMAL on V9 firmware.
