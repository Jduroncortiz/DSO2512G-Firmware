# Evidence classes (R7, single vocabulary)

| Tag | Meaning | Typical use |
|---|---|---|
| S | **Identified in stock firmware**: read directly from the stock binary or its decompressed RW image (addresses, bytes, literals, control flow) | descriptor bytes, call sites, buffer addresses |
| R | **Reconstructed from disassembly**: our source re-expresses the stock behaviour; may be bit-exact for the arithmetic but is not a byte-for-byte rebuild | acq_plan arithmetic, SPI1 frames |
| H | **Host-tested**: deterministic software test on a PC. Says nothing about electrical or peripheral behaviour | Gen-III host tests, R5 host tests |
| I | **Inference**: plausible reading not proven by code or measurement | "param looks decimation-like" |
| U | **Unknown / not established** | physical channel mapping, trigger position, sampling rate, register 0x16 meaning |
| HW | **Hardware-validated**: observed on the real instrument by the Operator | **nothing yet** |

The legacy letter V (used up to R6 for "verified in disassembly") is retired because it reads as "validated on hardware". Every legacy `(V)` tag was renamed `(S)` in R7; where a reconstruction rather than a plain identification is meant, the surrounding text says R. Any new claim must carry one of the six tags; claims without a tag are U.
