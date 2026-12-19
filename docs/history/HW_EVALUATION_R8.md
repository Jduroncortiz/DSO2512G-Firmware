# Hardware evaluation instructions — R7 and R8 candidates (NOT AUTHORIZED; nothing here permits any hardware action)
No physical programming, erasure or destructive operation is authorized by this document or by R8. Each step below needs separate, explicit Operator authorization when the Operator decides to run it. Wiring: use the established arrangement in HW_EVALUATION_R7.md section A (do not reconstruct it again).

## Stages (never conflate them)
| Stage | Meaning | Evidence that completes it |
|---|---|---|
| 1 Flash identification | JEDEC/ID reads (9F=EF4016, 90=EF15, AB=15, 15=6060) | ID log (historical operator evidence exists) |
| 2 Verified backup | >=2 identical full reads of the CURRENT instrument, SHA-256 recorded; immutable regions equal the historical reference, mutable regions may differ | `tools/compare_flash_reads.py` report |
| 3 Spare-chip programming | Program the built image into an unmounted spare W25Q32JV, read back, compare | read-back SHA-256 == built image SHA-256 |
| 4 In-circuit programming | Write the instrument's own flash (changed sectors only) | read-back compare, then power-on observation |
| 5 Demonstrated restoration | Rewrite the changed sectors from the verified BACKUP; whole-chip read-back equal to the backup AND stock operation confirmed | whole-chip SHA-256 == backup SHA-256 + functional check |
Only stage 5 shows that a candidate can be undone. Stages 1–4 do not.

## Preparation (software, no hardware) — superseded by R8.1
Use `recovery/OPERATOR_SESSION1_NONDESTRUCTIVE.md` (backup), then `recovery/OPERATOR_STAGES_R8_1.md` (build, spare chip, rehearsal, restore). The builder now takes the CURRENT verified instrument backup, not the historical donor (the donor remains a separate baseline-verification input). Programmer capability: `recovery/PROGRAMMER_CAPABILITY_R8_1.md` (AsProgrammer cannot do addressed erase/program; flashrom can, driver caveat).

## Controlled rehearsal (proposal, needs authorization per step)
A. Stage 3 on a spare chip with the full built image, read back, compare. B. On the instrument: rehearsal step R (the three inert extension sectors) then restore from the backup, as in OPERATOR_STAGES_R8_1.md (an identity rewrite is NOT used: a programmer would skip identical data and exercise nothing). C. Only then the changed sectors of the candidate; then restore them from the backup (stage 5).
Open physical questions (U): POWER-button hold duration during long writes; whether the 1 kΩ reset hold must stay during erase/program.

## Observations for the R7/R8 candidates after programming (each one observation; separate authorization)
Normal boot, keys, acquisition, power-off. USB screen opens; host enumerates CDC at the right speed; `#VER`; `#WAV3,1` (REF/EXP/LIVE fields). R8 only: `#MODE,LIVE` -> (a) LCD repaint, (b) terminal stays open and `#VER` answers, (c) waveform runs and REF increases between two `#WAV3,1`, (d) keys and power-off normal, (e) a changed setting persists across power-cycle. `#MODE,MSC` over CDC and the key fallback (press any key in the USB screen after a moment, no host traffic) must give the stock disk.
If anything is wrong: power off, restore per stage 5.

## Remaining Operator actions
1. Session 1 (reads + report); the historical donor file is optional (only for the region comparison).  2. Spare W25Q32JV chip (stage 3).  3. Decide per step whether to authorize stages 3/4/5 and the rehearsal.  4. Record read files and SHA-256 for every read.  5. Report POWER-hold/reset-hold behaviour during writes.  6. Missing archives/PC apps are not blocking this work (unchanged).
