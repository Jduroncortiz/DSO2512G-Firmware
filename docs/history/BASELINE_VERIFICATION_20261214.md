# V2.0.5-III full donor comparison — 14 December 2026

The complete 4 MiB V10.1.1-III donor supplied by fpv191 was checked against the previously reported SHA-256 and the frozen R1 recovery candidate. Both inputs remain private and unchanged. This establishes equality of the executable baseline, not authenticity as a manufacturer-signed image, correctness of calibration, or physical recovery.

- Donor SHA-256: `aeed0bd06ed00f6f6e2be014ef093d136cebcf9e8962cbb1015a8b5e50f7172a`.
- Stock image: flash `[0x30000, 0xCE400)`, 648192 bytes including 32-byte header.
- Application body: `[0x30020, 0xCE400)`, 648160 bytes.
- Application body SHA-256: `34ea72acf71454fb8a9170666cfd148e84dbccf53305fc79a118c25b59f6be9a` (matches the patcher's pinned baseline).
- SPL `[0,0x3000)`, application header and entire body: zero differing bytes.
- Whole-flash differences: 38400 bytes. Unit-specific and stored-data regions remain distinct. Do not copy donor identification or calibration to another instrument.

| Flash range (half-open) | Different bytes |
|---|---:|
| `0x000000–0x003000` | 0 |
| `0x003000–0x00F000` | 0 |
| `0x00F000–0x00F008` | 8 |
| `0x00F008–0x030000` | 0 |
| `0x030000–0x0CE400` | 0 |
| `0x0CE400–0x2B0000` | 0 |
| `0x2B0000–0x2B1000` | 75 |
| `0x2B1000–0x2B2000` | 63 |
| `0x2B2000–0x2F2000` | 0 |
| `0x2F2000–0x2F3000` | 19 |
| `0x2F3000–0x2FC800` | 38235 |
| `0x2FC800–0x400000` | 0 |

No recovery image, dump, per-unit ID or calibration bytes are included. No flash or hardware operation was performed. The R1 reconstruction was not modified. The source extension and standalone firmware remain experimentally compiled, not physically validated.

Reproduce the read-only comparison with `python3 tools/verify_stock_baseline.py DONOR.bin CANDIDATE.bin` using privately held inputs. It reports only hashes of the donor and executable, and aggregate difference counts. No output image is created.
