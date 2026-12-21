# V10-R16 — PC interoperability and compatibility matrix

**Nothing here is hardware-validated.** "Documented" means stated in repository material; "tested" means a host parser test with fixed strings.

| Item | Native V10 R16 | Modified stock R8.1 (frozen) | Community PC apps (`DSO2512G-APP-beta76`, `Flash-Tool-v1.5`, `Waveform-Creator-v1.1`) |
|---|---|---|---|
| Transport | USB CDC-ACM, bulk 0x81/0x01, 64 B FS / 512 B HS (descriptors tested) | stock CDC descriptors (VID 0x0483/PID 0x5740), requires the stock USB screen | not in the repository; not analysed — **unknown (U)** |
| Identification | `#VER` → `V10-NATIVE R16 PROTO=2` | `#VER` → `V2.0.5-III G3-USB-0.2 EXPERIMENTAL` | U |
| Capability discovery | `#CAPS` | none | U |
| Status / settings | `#STATUS`, `#SET?` | none | U |
| Measurements | `#MEAS` (stock-engine values, NOMINAL) | none (legacy `#MEAS` answers `#ERR`) | U |
| Display waveform | `#WAV2,1` (R8.1 framing, snapshot sourced; byte equivalence of rows with R8.1 = U) | `#WAV2,1` (modes other than 1 `#ERR,UNSUPPORTED`) | legacy `#WAV2` mode 2/3 semantics noted as unexamined (R7) |
| Raw samples | `#WAV3,1` (extended keys, `CAP` numeric) | `#WAV3,1` (`CAP=NA`) | U |
| Remote configuration | relative-step commands through the key control path | `#KEY` denied | U |
| `#MODE,*`, `#RMEM #WMEM #RFLASH #WFLASH #*FPGAREG*`, legacy MOD commands (`#ECHO #FB #DATA` …) | unsupported / absent by design | unsupported | MOD firmware commands are not claimed |
| Flashing / firmware update over USB | not provided | not provided | `Flash-Tool` target protocol U |
| Serial-number / unit identifiers | not exported | not exported | — |

**Not claimed:** compatibility with any community application; older MOD firmware version strings are not spoofed. Obtaining the applications and capturing their traffic (on a real device with the frozen R8.1 firmware, with the operator's authorization) is required before any matrix cell marked U can be filled.

## PC utility (`tools/dso_pc.py`)
Real device required; `discover`, `status`, `set`, `meas`, `wav3 <csv>`, `cmd` (remote-configuration commands only). CSV has raw codes and, only when the device reports `TIMING=NOMINAL`, a nominal time column; provenance goes in the header comment. Parser test: `python3 tools/test_dso_pc.py`.
