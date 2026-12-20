#!/usr/bin/env python3
"""Runs the ARM-COMPILED native acq_derive (from out/v10_app.elf, soft-float libgcc) in a Unicorn ARM model against the stock-derived vectors:
confirms the shipped ARM object code (not just the host build) reproduces the stock results. Usage: emu_arm_derive.py ELF VECTORS [MAXN]"""
import sys, struct, subprocess, re
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_ARM
from unicorn.arm_const import *
elf, vec = sys.argv[1], sys.argv[2]; maxn = int(sys.argv[3]) if len(sys.argv) > 3 else 600
nm = subprocess.check_output(['arm-none-eabi-nm', elf]).decode(); sym = {l.split()[2]: int(l.split()[0], 16) for l in nm.splitlines() if len(l.split()) == 3}
out = subprocess.check_output(['arm-none-eabi-readelf', '-lW', elf]).decode()
segs = [(int(m.group(1), 16), int(m.group(2), 16), int(m.group(3), 16)) for m in re.finditer(r'LOAD\s+0x([0-9a-f]+)\s+0x([0-9a-f]+)\s+0x[0-9a-f]+\s+0x([0-9a-f]+)', out)]
data = open(elf, 'rb').read()
def mk():
    u = Uc(UC_ARCH_ARM, UC_MODE_ARM); u.mem_map(0x80000000, 0x400000)
    u.mem_map(0x00000000, 0x400000) if False else None
    for off, va, fs in segs:
        base = va & ~0xFFF
        try: u.mem_map(base, ((va + 0x20000 - base) + 0xFFF) & ~0xFFF)
        except Exception: pass
        u.mem_write(va, data[off:off + fs])
    return u
n = ok = bad = 0; div0 = 0
import itertools
lines = [l for l in open(vec) if l.startswith('DERIVE') and l.split()[7] == '0']
sample = lines[:maxn]
for l in sample:
    t = l.split(); img = bytes.fromhex(t[1]); clk, w8, w12, w16, w20 = map(int, t[2:7]); post = bytes.fromhex(t[9]); ram = tuple(map(int, t[10:14]))
    u = mk() if n == 0 else u
    IMG, RAM, NT, STK = 0x80300000, 0x80301000, 0x80301100, 0x80380000
    u.mem_write(IMG, img); u.mem_write(RAM, struct.pack('<IIIII', clk, w8, w12, w16, w20)); u.mem_write(NT, b'\0')
    u.reg_write(UC_ARM_REG_SP, STK); u.reg_write(UC_ARM_REG_LR, 0x80310000); u.reg_write(UC_ARM_REG_R0, IMG); u.reg_write(UC_ARM_REG_R1, RAM); u.reg_write(UC_ARM_REG_R2, NT)
    u.emu_start(sym['acq_derive'], 0x80310000, count=3000000)
    rc = u.reg_read(UC_ARM_REG_R0); got = bytes(u.mem_read(IMG, 0x159)); r2 = struct.unpack('<IIIII', bytes(u.mem_read(RAM, 20)))
    n += 1
    if got == post and r2[1:] == ram and rc in (0, 0xFFFFFFE1): ok += 1
    else:
        bad += 1
        if bad < 4: print('MISMATCH', n, [(hex(i), got[i], post[i]) for i in range(0x159) if got[i] != post[i]][:4], hex(rc))
print('ARM-compiled acq_derive vs stock-derived vectors: %d run, %d match, %d mismatch' % (n, ok, bad))
sys.exit(1 if bad else 0)
