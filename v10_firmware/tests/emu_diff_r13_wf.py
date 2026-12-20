#!/usr/bin/env python3
"""V10-R13 differential vectors for the waveform column pipeline: stock 0x8001204C (+0x8001237C), 0x80007DF8 and 0x80011B34 executed in the Unicorn ARM model.
Only recording/data stubs for peripherals (FPGA reads supply caller-chosen arbitrary bytes). No instrument is simulated. Usage: emu_diff_r13_wf.py STOCK_BODY OUT"""
import sys, struct, random, hashlib
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_ARM, UC_HOOK_CODE
from unicorn.arm_const import *
body = open(sys.argv[1], 'rb').read()
assert hashlib.sha256(body).hexdigest() == '34ea72acf71454fb8a9170666cfd148e84dbccf53305fc79a118c25b59f6be9a'
S, RET, RA, RB = 0x801B1FB8, 0x80300000, 0x80500000, 0x80500800
REC = 0x38A + 300
rnd = random.Random(20261225)
class M:
    def __init__(s, stubs=None):
        s.u = Uc(UC_ARCH_ARM, UC_MODE_ARM); s.u.mem_map(0x80000000, 0x400000); s.u.mem_write(0x80000000, body); s.u.mem_map(0x80400000, 0x200000); s.stubs = stubs or {}
        s.u.hook_add(UC_HOOK_CODE, s.hook)
    def hook(s, uc, a, sz, ud):
        f = s.stubs.get(a)
        if f is not None:
            r = f(uc, [uc.reg_read(UC_ARM_REG_R0 + i) for i in range(4)]); uc.reg_write(UC_ARM_REG_R0, r or 0); uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))
    def run(s, pc, regs=(), n=2000000):
        s.u.reg_write(UC_ARM_REG_SP, 0x80380000); s.u.reg_write(UC_ARM_REG_LR, RET)
        for i, v in enumerate(regs): s.u.reg_write(UC_ARM_REG_R0 + i, v)
        s.u.emu_start(pc, RET, count=n)
def setS(m, mode, s1, s2, e0, e2, fm, voff, ef=0):
    img = bytearray(m.u.mem_read(S, 0x159)); img[0] = mode; img[1] = s1; img[2] = s2; img[0xEF] = ef; img[0xF4] = 0
    img[0xE0:0xE2] = struct.pack('<H', e0); img[0xE2:0xE4] = struct.pack('<H', e2); img[0xE4:0xE8] = struct.pack('<f', fm) if fm is not None else b'\0\0\0\0'
    img[0x88:0x8C] = struct.pack('<i', voff[0]); img[0xC8:0xCC] = struct.pack('<i', voff[1]); m.u.mem_write(S, bytes(img)); return bytes(img)
def arr(n, kind):
    if kind == 0: return bytes(rnd.randrange(256) for _ in range(n))
    v = rnd.randrange(30, 220); o = bytearray()
    for _ in range(n): v = max(0, min(255, v + rnd.randrange(-3, 4))); o.append(v)
    return bytes(o)
out = []
for k in range(500):
    e0 = rnd.choice([0, 0, rnd.randrange(0, 40)]); e2 = rnd.choice([299, e0 + 49, e0 + 50, rnd.randrange(e0, 300), e0 + rnd.randrange(0, 60)]); e2 = min(299, max(e0, e2))
    mode = rnd.choice([0, 1, 2]); ch = rnd.choice([0, 1]); voff = (rnd.choice([0, rnd.randrange(-60, 60), rnd.randrange(-400, 400)]), rnd.choice([0, rnd.randrange(-60, 60)]))
    m = M(); setS(m, mode, 1, 0, e0, e2, 1.0, voff)
    rec = bytearray(REC); rec[0] = ch
    kind = rnd.choice([0, 1, 1]); mxs = bytearray(arr(300, kind)); d = arr(300, 1)
    mns = bytearray(rnd.choice([0, 1, 2, 4, 8, 12, 20]) and max(0, mxs[i] - rnd.randrange(0, rnd.choice([1, 3, 8, 14, 30]))) or rnd.randrange(256) for i in range(300))
    if kind == 0: mns = bytearray(arr(300, 0))
    rec[0x25E:0x25E + 300] = mxs; rec[0x38A:0x38A + 300] = mns
    for i in range(4, 0x25E): rec[i] = rnd.randrange(256) if rnd.random() < 0.05 else 0
    m.u.mem_write(RA, bytes(rec)); m.run(0x8001204C, (RA,))
    out.append('ROWS %d %d %d %d %d %d %s %s' % (mode, e0, e2, voff[0], voff[1], ch, bytes(rec).hex(), bytes(m.u.mem_read(RA, REC)).hex()))
FMS = [1.0, 1.0, 0.5, 2.0, 3.0, 0.3333, 1.5, 2.5, 0.25, 4.0, 5.5, 10.0, 0.9, 1.1, 7.25, 0.1]
for k in range(400):
    e0 = rnd.choice([0, 0, rnd.randrange(0, 60)]); e2 = min(299, e0 + rnd.choice([0, 1, 10, 100, 299])); e2 = max(e0, e2); fm = rnd.choice(FMS + [rnd.uniform(0.05, 20)]); fm = struct.unpack('<f', struct.pack('<f', fm))[0]
    s2 = rnd.choice([0, 1, 1]); mode = rnd.choice([0, 1])
    if (e2 + 2) * fm > 6900: continue
    m = M({0x8001C42C: lambda uc, r: 0, 0x8001331C: lambda uc, r: 0}); setS(m, mode, 1, s2, e0, e2, fm, (0, 0))
    a = arr(7000, rnd.choice([0, 1])); b = arr(7000, rnd.choice([0, 1])); m.u.mem_write(0x801EDB80, a); m.u.mem_write(0x801EF6D8, b)
    ra = bytes(rnd.randrange(256) for _ in range(REC)); rb = bytes(rnd.randrange(256) for _ in range(REC)); m.u.mem_write(RA, ra); m.u.mem_write(RB, rb); m.run(0x80007DF8, (RA, RB))
    need = int((e2 + 2) * fm) + 3
    out.append('DECI %d %d %d %d %s %s %s %s %s %s' % (s2, e0, e2, struct.unpack('<I', struct.pack('<f', fm))[0], a[:need].hex(), b[:need].hex(), ra[0x25E:].hex(), rb[0x25E:].hex(), bytes(m.u.mem_read(RA + 0x25E, 600)).hex(), bytes(m.u.mem_read(RB + 0x25E, 600)).hex()))
for k in range(300):
    e0 = rnd.choice([0, rnd.randrange(0, 100)]); e2 = max(e0, min(299, e0 + rnd.choice([0, 5, 100, 299]))); s2 = rnd.choice([0, 1, 2]); s1 = rnd.choice([1, 5, 4]); flag = rnd.choice([0, 1, 7])
    n = e2 - e0 + 1; p0 = bytes(rnd.randrange(256) for _ in range(2 * n)); p1 = bytes(rnd.randrange(256) for _ in range(2 * n))
    def rd(uc, r, p0=p0, p1=p1):
        data = p0 if r[2] == 0 else p1; assert r[1] == len(data); uc.mem_write(r[0], data)
    m = M({0x8000F6AC: lambda uc, r: 0, 0x80003E0C: lambda uc, r: 0, 0x800134F4: lambda uc, r: 1, 0x80015344: rd}); setS(m, 1, s1, s2, e0, e2, None, (0, 0)); m.u.mem_write(0x801F1390, bytes([flag]))
    ra = bytes(rnd.randrange(256) for _ in range(REC)); rb = bytes(rnd.randrange(256) for _ in range(REC)); m.u.mem_write(RA, ra); m.u.mem_write(RB, rb); m.run(0x80011B34, (RA, RB))
    out.append('MAXM %d %d %d %d %d %s %s %s %s %s %s' % (s1, s2, flag, e0, e2, p0.hex(), p1.hex(), ra[0x25E:].hex(), rb[0x25E:].hex(), bytes(m.u.mem_read(RA + 0x25E, 600)).hex(), bytes(m.u.mem_read(RB + 0x25E, 600)).hex()))
open(sys.argv[2], 'w').write('\n'.join(out) + '\n'); print(len(out), 'vectors')
