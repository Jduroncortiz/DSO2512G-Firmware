# Community research backlog

> **Experimental firmware. Not physically validated and not intended for general installation. Hardware evaluation must follow the documented backup, recovery qualification and controlled commissioning procedures.**

Items below are **community-reported findings, not independently validated conclusions.** Respect authorship and redistribution restrictions of every contributor's work; do not copy third-party code or text without a clear licence. No functional firmware change, correction table or calibration change is made on the basis of these reports at this stage.

## CAL-01 — Nonlinear voltage measurement error (reported by fpv191)
* **Report:** voltage measurement errors that depend on vertical position, V/div, Time/div, the active channel combination and the voltage polarity; the stock calibration reportedly cannot compensate adequately.
* **Status:** open, unvalidated, no reproduction by this project.
* **Future investigation must separate** (a) analogue front-end behaviour, (b) ADC acquisition, (c) FPGA processing, (d) calibration arithmetic, (e) measurement algorithms, (f) display-coordinate conversion.
* **Rule:** distinguish *stock-algorithm equivalence* (host/emulator equality with the stock code, what this project can show) from *physical measurement accuracy* (needs a calibrated reference on hardware and is a separate, Operator-authorised activity). Equivalence tests say nothing about accuracy. Introduce **no** correction tables or functional changes now.
* **Coordination:** share findings with the skysurf calibration/acquisition work where appropriate.

## COMPAT-01 — V10 PCB revision compatibility (reported by fpv191)
* **Report:** a potential compatibility concern between V2.0.5-III **MOD** firmware and **PCB V10.1-III**.
* **This project's instrument:** PCB **V10.1.1-III** with stock V2.0.5-III. The identifiers are **not** assumed equivalent.
* **Action:** registered as entry HW-B in `docs/HARDWARE_QUALIFICATION_MATRIX.md`; no support claim is made for V10.1-III.

## COMMUNITY-01 — Upcoming fpv191 V10 release
* **Awaiting:** release notes describing the UI feature port (by Tim), factory bug fixes, custom additions and remaining measurement limitations.
* **After release:** review the technical findings, respecting authorship and redistribution restrictions; no code or binaries are imported. Coordinate calibration/acquisition research with skysurf where appropriate.
* Credit lines already recorded: `LICENSES_AND_PROVENANCE.md`.
