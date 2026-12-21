#!/usr/bin/env python3
"""R25 static audit: the native SPI0 (flash) path is strictly read-only. Source-level evidence only (not a hardware statement).
Checks: (1) NOR_RO_OP_READ is 0x03 and is the only opcode ever placed into a flash command buffer; (2) only nor_ro.c references the SPI0 controller / flash handle;
(3) no flash write-class opcode literal (WREN 06, PP 02, SE 20, BE 52/D8, CE C7/60, WRSR 01/31/11, WRVECR..) is used in a command assignment; (4) main/app/saved-record code reaches flash only through nor_ro_read."""
import re, sys, pathlib
root = pathlib.Path(__file__).resolve().parent.parent
src = list(root.glob("shared_f1c100s/src/*.c")) + list(root.glob("targets/v10_app/*.c")) + list(root.glob("shared_f1c100s/include/*.h")) + list(root.glob("targets/v10_app/*.h"))
bad = []
h = (root / "shared_f1c100s/include/nor_ro.h").read_text()
m = re.search(r"#define\s+NOR_RO_OP_READ\s+(0x[0-9A-Fa-f]+)", h)
if not m or int(m.group(1), 16) != 3: bad.append("NOR_RO_OP_READ is not 0x03")
for f in src:
    t = f.read_text(errors="replace")
    if f.name not in ("nor_ro.c", "f1c100s_spi.h", "f1c100s_spi.c") and re.search(r"F1C_SPI0_BASE|\bspi0\b", t): bad.append(f"{f.name}: references SPI0 directly")
    if f.name != "nor_ro.c" and re.search(r"\bf1c_spi_xfer\s*\(\s*&?spi0", t): bad.append(f"{f.name}: SPI0 transfer outside nor_ro.c")
nr = (root / "shared_f1c100s/src/nor_ro.c").read_text()
for mm in re.finditer(r"cmd\[\d\]\s*=\s*([^;]+);", nr):
    if mm.group(1).strip().split()[0] not in ("NOR_RO_OP_READ", "(uint8_t)(addr", "(uint8_t)addr"): bad.append("nor_ro.c: unexpected command byte source: " + mm.group(1))
if len(re.findall(r"f1c_spi_xfer\(&spi0", nr)) != 2: bad.append("nor_ro.c: unexpected number of SPI0 transfers")
if re.search(r"\bnor_ro_(write|erase|program)\b", "".join(f.read_text(errors="replace") for f in src)): bad.append("write-class API present")
# only nor_ro_read / nor_ro_init callers
for f in src:
    for mm in re.finditer(r"\bnor_ro_(\w+)", f.read_text(errors="replace")):
        if mm.group(1) not in ("read", "init", "h") and not mm.group(0).startswith("nor_ro_h"): bad.append(f"{f.name}: nor_ro_{mm.group(1)}")
print("audit_ro: FAIL\n  " + "\n  ".join(sorted(set(bad))) if bad else "audit_ro OK: SPI0 only via nor_ro_read (opcode 0x03), no write-class path in source")
sys.exit(1 if bad else 0)
