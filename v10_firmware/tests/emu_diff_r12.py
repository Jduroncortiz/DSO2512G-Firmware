#!/usr/bin/env python3
"""V10-R12 differential vectors for the analogue front end: stock routines executed in a Unicorn ARM model from the stock body (no instrument data;
arbitrary settings/calibration bytes). Stubs only record calls. Usage: emu_diff_r12.py STOCK_BODY OUT_VECTORS"""
import sys, struct, random, hashlib
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_ARM, UC_HOOK_CODE, UC_HOOK_MEM_WRITE
from unicorn.arm_const import *
body = open(sys.argv[1], 'rb').read()
assert hashlib.sha256(body).hexdigest() == '34ea72acf71454fb8a9170666cfd148e84dbccf53305fc79a118c25b59f6be9a'
S, CAL, RET, SH = 0x801B1FB8, 0x801F1300, 0x80300000, 0x8009E2D8
rnd = random.Random(20261223)
class M:
    def __init__(s, stubs=()):
        s.u = Uc(UC_ARCH_ARM, UC_MODE_ARM); s.u.mem_map(0x80000000, 0x400000); s.u.mem_write(0x80000000, body); s.u.mem_map(0x01C00000, 0x400000)
        s.stubs = set(stubs); s.calls = []; s.pd = []
        s.u.hook_add(UC_HOOK_CODE, s.hook); s.u.hook_add(UC_HOOK_MEM_WRITE, s.mw)
    def hook(s, uc, a, sz, ud):
        if a in s.stubs:
            s.calls.append((a, [uc.reg_read(r) for r in (UC_ARM_REG_R0, UC_ARM_REG_R1)])); uc.reg_write(UC_ARM_REG_R0, 0); uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))
    def mw(s, uc, acc, addr, size, val, ud):
        if addr == 0x01C2087C: s.pd.append(val & 0xFFFFFFFF)
    def run(s, pc, regs=(), n=400000):
        s.u.reg_write(UC_ARM_REG_SP, 0x80380000); s.u.reg_write(UC_ARM_REG_LR, RET)
        for i, v in enumerate(regs): s.u.reg_write(UC_ARM_REG_R0 + i, v)
        s.u.emu_start(pc, RET, count=n)
        return s.u.reg_read(UC_ARM_REG_R0)
out = []
SPECIAL = [10000, 20000, 40000, 50000, 100000, 200000, 500, 1000, 2000, 5000, 1000000, 2000000, 5000000, 10000000, 499999, 500000, 500099, 20000000, 0, -5]
for k in range(600):
    v = rnd.choice(SPECIAL + [rnd.randrange(-10**6, 10**8) for _ in range(6)]); m = M()
    m.u.mem_map(0x80400000, 0x1000); m.u.mem_write(0x80400000, b'\xAA\xAA\xAA')
    m.run(0x800209CC, (v & 0xFFFFFFFF, 0x80400000, 0x80400001, 0x80400002))
    f = bytes(m.u.mem_read(0x80400000, 3)); out.append('GAIN %d %d %d %d' % (v, f[0], f[1], f[2]))
for k in range(600):
    ch = k & 1; m = M({0x80012934}); sh = rnd.randrange(2**32); w0 = rnd.choice([rnd.randrange(2**32), rnd.randrange(2) | rnd.randrange(2) << 8 | rnd.randrange(2) << 16 | rnd.randrange(2) << 24]); f3 = rnd.randrange(2)
    m.u.mem_write(SH + 8, struct.pack('<I', sh)); m.run(0x80012624 if ch else 0x800125D0, (w0, f3))
    out.append('PACK %d %d %d %d %d' % (ch, sh, w0, f3, struct.unpack('<I', bytes(m.u.mem_read(SH + 8, 4)))[0]))
for k in range(100):
    sh = rnd.randrange(2**32); m = M(); init = rnd.randrange(2**32); m.u.mem_write(0x01C2087C, struct.pack('<I', init)); m.run(0x80012934, (sh,))
    out.append('SHIFT %d %d %d %s' % (sh, init, len(m.pd), ' '.join(map(str, m.pd))))
for k in range(50):
    s2 = rnd.choice([0, 1, 2]); m = M(); m.u.mem_write(SH + 8, struct.pack('<I', rnd.randrange(2**32))); w = struct.unpack('<I', bytes(m.u.mem_read(SH + 8, 4)))[0]
    m.u.mem_write(SH + 8, struct.pack('<I', w)); m.run(0x80012914 if False else 0x80012914, (1 if s2 == 1 else 0,))   # 0x80012914(arg): arg==0 -> set bit16
    out.append('B16 %d %d %d' % (w, 1 if s2 == 1 else 0, struct.unpack('<I', bytes(m.u.mem_read(SH + 8, 4)))[0]))
for k in range(800):
    ch = k & 1; img = bytearray(rnd.randrange(256) for _ in range(0x159)); cal = bytearray(rnd.randrange(256) for _ in range(0x90))
    img[0x4A] = rnd.randrange(14); img[0x8C] = rnd.randrange(14); img[1] = rnd.choice([1, 1, 4, 5])
    for o in (0x4C, 0x90): img[o:o+4] = struct.pack('<i', rnd.choice(SPECIAL[:-2] + [rnd.randrange(1, 10**7)]))
    for o in (0x58, 0x98): img[o:o+8] = struct.pack('<q', rnd.choice([0, rnd.randrange(-10**6, 10**6), rnd.randrange(-10**11, 10**11), rnd.randrange(-2**40, 2**40)]))
    for o in (0x80, 0x84, 0x88, 0x8C): cal[o:o+4] = struct.pack('<I', rnd.choice([1000, 1000, rnd.randrange(900, 1100), rnd.randrange(2**32)]))
    for i in range(28): cal[4*i:4*i+4] = struct.pack('<i', rnd.choice([0, 0, rnd.randrange(-3000, 3000), rnd.randrange(-2**31, 2**31)])) if 4*i + 4 <= 0x80 else cal[4*i:4*i+4]
    m = M({0x8000F9BC}); m.u.mem_write(S, bytes(img)); m.u.mem_write(CAL, bytes(cal)); m.u.mem_write(0x8009E2BC, struct.pack('<II', 0, 0))
    try: m.run(0x80009368 if ch else 0x80008910)
    except Exception as e: continue
    c = m.calls[-1][1]; out.append('OFFS %d %s %s %d %d' % (ch, bytes(img).hex(), bytes(cal).hex(), c[0], c[1]))
for k in range(300):
    a = rnd.choice([rnd.randrange(2**32), rnd.randrange(0, 4000000), rnd.randrange(3300000)]); b = rnd.choice([rnd.randrange(2**32), rnd.randrange(0, 4000000)])
    m = M(); m.u.mem_map(0x80400000, 0x1000); regs = []
    m.u.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: (regs.append((uc.reg_read(UC_ARM_REG_R0), uc.reg_read(UC_ARM_REG_R1))), uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))) if ad == 0x80015468 else None)
    m.run(0x8000F9BC, (a, b)); out.append('DAC %d %d %d' % (a, b, regs[-1][1]) if regs[-1][0] == 0x13 else 'BAD')

# --- APPLY: whole stock 0x80008BA0 (CH-A) / 0x800095FC (CH-B) with only the FPGA register write 0x80015468 recorded; PD writes recorded by memory hook
for k in range(600):
    ch = k & 1; img = bytearray(rnd.randrange(256) for _ in range(0x159)); cal = bytearray(rnd.randrange(256) for _ in range(0x90))
    img[0x4A] = rnd.randrange(14); img[0x8C] = rnd.randrange(14); img[1] = rnd.choice([1, 1, 4, 5]); img[2] = rnd.choice([0, 1, 1, 2]); img[0x74] = rnd.choice([0, 1, 2]); img[0xB4] = rnd.choice([0, 1, 2])
    for o in (0x4C, 0x90): img[o:o+4] = struct.pack('<i', rnd.choice(SPECIAL[:-2] + [rnd.randrange(1, 10**7)]))
    for o in (0x58, 0x98): img[o:o+8] = struct.pack('<q', rnd.choice([0, rnd.randrange(-10**6, 10**6), rnd.randrange(-10**11, 10**11)]))
    for o in (0x80, 0x84, 0x88, 0x8C): cal[o:o+4] = struct.pack('<I', rnd.choice([1000, rnd.randrange(900, 1100), rnd.randrange(2**32)]))
    sh = rnd.randrange(2**32); da, db = rnd.randrange(2**32), rnd.randrange(2**32); pdi = rnd.randrange(2**32)
    m = M(); ev = []
    m.u.mem_write(S, bytes(img)); m.u.mem_write(CAL, bytes(cal)); m.u.mem_write(SH + 8, struct.pack('<I', sh)); m.u.mem_write(0x8009E2BC, struct.pack('<II', da, db)); m.u.mem_write(0x01C2087C, struct.pack('<I', pdi))
    m.u.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: (ev.append(('R', uc.reg_read(UC_ARM_REG_R0), uc.reg_read(UC_ARM_REG_R1))), uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))) if ad == 0x80015468 else None)
    m.u.hook_add(UC_HOOK_MEM_WRITE, lambda uc, acc, addr, size, val, ud: ev.append(('P', val & 0xFFFFFFFF, 0)) if addr == 0x01C2087C else None)
    try: m.run(0x800095FC if ch else 0x80008BA0)
    except Exception: continue
    out.append('APPLY %d %s %s %d %d %d %d %s' % (ch, bytes(img).hex(), bytes(cal).hex(), sh, da, db, pdi, ' '.join('%s%d,%d' % e for e in ev)))

for k in range(40):
    sh = rnd.randrange(2**32); pdi = rnd.randrange(2**32); m = M(); ev = []
    m.u.mem_write(SH + 8, struct.pack('<I', sh)); m.u.mem_write(0x01C2087C, struct.pack('<I', pdi))
    def hk(uc, ad, sz, ud, ev=ev):
        if ad == 0x80010E74: ev.append(('C', uc.reg_read(UC_ARM_REG_R0), uc.reg_read(UC_ARM_REG_R1), uc.reg_read(UC_ARM_REG_R2), uc.reg_read(UC_ARM_REG_R3))); uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))
        elif ad == 0x80003E0C: uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))
        elif ad == 0x80010EB0:
            cur = struct.unpack('<I', bytes(uc.mem_read(0x01C2087C, 4)))[0]; mask = uc.reg_read(UC_ARM_REG_R1); nv = cur & ~mask & 0xFFFFFFFF; ev.append(('P', nv, 0, 0, 0)); uc.mem_write(0x01C2087C, struct.pack('<I', nv)); uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))
    m.u.hook_add(UC_HOOK_CODE, hk)
    m.u.hook_add(UC_HOOK_MEM_WRITE, lambda uc, acc, addr, size, val, ud, ev=ev: ev.append(('P', val & 0xFFFFFFFF, 0, 0, 0)) if addr == 0x01C2087C else None)
    m.run(0x80012520)
    out.append('INIT %d %d %s' % (sh, pdi, ' '.join('%s%d,%d,%d,%d' % e for e in ev)))
open(sys.argv[2], 'w').write('\n'.join(out) + '\n'); print(len(out), 'vectors', sum(l.startswith('OFFS') for l in out), 'offs')
