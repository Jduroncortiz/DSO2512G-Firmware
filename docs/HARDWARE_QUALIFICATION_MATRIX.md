# Hardware qualification matrix (future)

> **Experimental firmware. Not physically validated and not intended for general installation. Hardware evaluation must follow the documented backup, recovery qualification and controlled commissioning procedures.**

Nothing in this matrix has been executed. It records which hardware/firmware combinations must be **qualified separately**; identifiers must never be assumed equivalent.

| ID | PCB revision | Stock firmware / variant | Status | Source of the entry |
|---|---|---|---|---|
| HW-A | **V10.1.1-III** | stock V2.0.5-III | The only configuration targeted by this project (`COMPATIBILITY.md`). Recovery qualification not yet performed. | Project (Operator's own instrument) |
| HW-B | **V10.1-III** | V2.0.5-III **MOD** firmware (third-party community build) | **Unknown / unvalidated.** A community member reports a potential compatibility concern. `V10.1-III` and `V10.1.1-III` are **not** assumed to be the same board. Would need its own identification, flash/recovery qualification and comparison. | COMPAT-01 (community-reported, not independently validated) |
Qualification prerequisites per entry: documented backup of the unit, recovery path demonstrated, controlled commissioning plan (`docs/V10_NATIVE_EVALUATION_PLAN.md`), Operator authorisation. See also `docs/COMMUNITY_RESEARCH_BACKLOG.md`.
