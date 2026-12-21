#!/usr/bin/env python3
"""R22: Unicorn runs of the stock AUTO dispatcher 0x8000577C (which calls the unmodified vertical stages 0x80008568/0x80008F6C, the CH-A/CH-B timebase stages 0x80008430/0x80008D90,
the entry helpers 0x8000BF1C/0x8001C0C4/0x8001C134 and position words 0x80019D7C/0x80019DEC). Only hardware/timer/UI calls are stubbed and logged. Reverse engineering only:
no instrument, FPGA or acquisition data is simulated; the inputs are controlled isolated register values for the decision logic.
Usage: emu_diff_r22_auto.py STOCK_BODY OUT"""
import sys, struct, random
from unicorn import *
from unicorn.arm_const import *
body = open(sys.argv[1], 'rb').read(); S = 0x801B1FB8; BLK = 0x8009E318; AST = 0x8009E3A0; N = 0x160
RECA = 0x801B25C0; RECB = 0x801B2A76; INITTB = 0x8009E30C
TID = {0x801F1DEC: 0, 0x801F1DF8: 1, 0x801F1DE0: 2, 0x801F1E04: 3}
def mk():
    u = Uc(UC_ARCH_ARM, UC_MODE_ARM); u.mem_map(0x80000000, 0x400000); u.mem_write(0x80000000, body); u.mem_map(0x80400000, 0x200000); return u
def run(u, key, mask, ext, ctr):
    log = []; q = list(ext)
    def stub(uc, a, sz, ud):
        r0 = uc.reg_read(UC_ARM_REG_R0); r1 = uc.reg_read(UC_ARM_REG_R1)
        if a == 0x8000F238: log.append('S%d' % r0)
        elif a == 0x8000F378:
            hi, lo = q.pop(0) if q else (0, 0); uc.mem_write(r0, bytes([hi])); uc.mem_write(r1, bytes([lo])); log.append('R')
        elif a == 0x8000F3D8: uc.mem_write(r0, struct.pack('<I', ctr)); log.append('C')
        elif a == 0x8000FC58: log.append('T')
        elif a == 0x80003E0C: log.append('t%d:%x' % (TID[r0], r1))
        elif a == 0x80001960: i = TID[r0]; log.append('X%d' % i); uc.reg_write(UC_ARM_REG_R0, (mask >> i) & 1)
        elif a == 0x8001D714: log.append('F%d' % r0)
        elif a == 0x80019C18: log.append('P%x' % r0)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))
    for a in (0x8000F238, 0x8000F378, 0x8000F3D8, 0x8000FC58, 0x80003E0C, 0x80001960, 0x8001D714, 0x8001D710, 0x80019C18, 0x8000A8DC):
        u.hook_add(UC_HOOK_CODE, stub, begin=a, end=a)
    u.reg_write(UC_ARM_REG_R0, key); u.reg_write(UC_ARM_REG_SP, 0x80380000); u.reg_write(UC_ARM_REG_LR, 0x80300000); u.emu_start(0x8000577C, 0x80300000, count=400000)
    return [l for l in log if l not in ('D',)]
def hx(b): return bytes(b).hex()
def p32(v): return struct.pack('<i', v)
rnd = random.Random(22); o = open(sys.argv[2], 'w')
def pos(): return rnd.choice([0, 0, rnd.randrange(-40, 40), rnd.randrange(-130, 130), rnd.randrange(-100000, 100000)])
def pair():
    k = rnd.randrange(6)
    if k == 0: return (rnd.randrange(0xE4, 256), rnd.randrange(0, 0x1D))          # clipped both
    if k == 1: return (rnd.randrange(0xE4, 256), rnd.randrange(0x1D, 0x80))       # clipped top
    if k == 2: return (rnd.randrange(0x80, 0xE4), rnd.randrange(0, 0x1D))         # clipped bottom
    if k == 3:
        lo = rnd.randrange(0x1D, 0xC0); return (min(0xE3, lo + rnd.randrange(0, 0x40)), lo)   # within window
    if k == 4:
        lo = rnd.randrange(0x60, 0x7C); return (lo + rnd.randrange(0, 0x30), lo)    # small signal near centre
    return (rnd.randrange(0, 256), rnd.randrange(0, 256))
ncase = 0
for n in range(3000):
    kind = rnd.choice(['run'] * 6 + ['runhold'] * 2 + ['cancel', 'start', 'starth', 'idle'])
    s = bytearray(rnd.getrandbits(8) for _ in range(N)); a = bytearray(rnd.getrandbits(8) for _ in range(0x20))
    s[0] = rnd.randrange(0, 3); s[2] = rnd.randrange(0, 2); s[0x40] = rnd.randrange(0, 2); s[0x43] = rnd.randrange(0, 2)
    s[0x131] = 0 if rnd.random() < 0.85 else 1; s[0x145] = 0 if rnd.random() < 0.75 else 1; s[0x142] = 0
    s[0x74] = rnd.randrange(0, 2); s[0xB4] = rnd.randrange(0, 2)
    s[0x4A] = rnd.choice([rnd.randrange(1, 14), 8, 9, 5, 4, 13, 1]); s[0x8C] = rnd.choice([rnd.randrange(1, 14), 8, 9, 5, 4, 13, 1])
    s[0x14] = rnd.randrange(0, 36)
    for off, v in ((0x50, pos()), (0x94, pos()), (0x88, pos()), (0xC8, pos()), (0x4C, rnd.randrange(1, 100000)), (0x90, rnd.randrange(1, 100000)), (0x78, rnd.getrandbits(15)), (0xB8, rnd.getrandbits(15))):
        s[off:off + 4] = p32(v)
    if kind in ('run', 'runhold', 'cancel'): s[1] = 4
    elif kind == 'idle': s[1] = rnd.choice([1, 1, 2, 3, 5])
    else: s[1] = 1
    if kind == 'runhold': s[0x142] = 1
    for i in (4, 5, 6, 7, 8, 0xB, 0xC, 0xD, 0xE, 0xF, 0x10, 0x11, 0x13, 0x15, 0x16, 0x17): a[i] = 0
    a[4] = rnd.choice([0, 0, 1, 1]); a[5] = rnd.randrange(0, 6); a[6] = rnd.choice([0, 1, 1, 1, 2]); a[7] = rnd.randrange(0, 2); a[8] = rnd.randrange(0, 2)
    a[9] = rnd.randrange(0, 2); a[0xA] = rnd.randrange(0, 2)
    a[0xB] = rnd.randrange(0, 10); a[0xC] = rnd.randrange(0, 10); a[0xD] = rnd.choice([a[0xB], rnd.randrange(0, 10)]); a[0xE] = rnd.choice([a[0xC], rnd.randrange(0, 10)])
    a[0xF] = rnd.choice([0, 0, rnd.randrange(0, 11), 9, 10]); a[0x10] = rnd.choice([0, 0, 1, 2])
    a[0x12:0x14] = struct.pack('<H', rnd.randrange(0, 256)); a[0x14:0x16] = struct.pack('<H', rnd.randrange(0, 256))
    key = {'run': 0, 'runhold': 0, 'cancel': 0xF, 'start': 0xA, 'starth': 0x8A, 'idle': rnd.choice([0, 0xA, 0x8A, 0xF])}[kind]
    if kind == 'run' and rnd.random() < 0.1: key = 0x10
    mask = rnd.getrandbits(4)
    if kind == 'run' and rnd.random() < 0.6: mask |= 1 << 2          # total timer: mostly not expired
    if kind == 'run': mask &= ~(1 << 2) if rnd.random() < 0.9 else mask
    ext = [pair(), pair()]; ctr = rnd.choice([0, 1, 2, rnd.randrange(2, 5000), rnd.randrange(5000, 2 ** 31), 0xFFFFFFFF, 200, 7, 1000000])
    ra = (rnd.randrange(0, 256), rnd.randrange(0, 256)); rb = (rnd.randrange(0, 256), rnd.randrange(0, 256))
    if rnd.random() < 0.5: ra = (rnd.randrange(0x80, 256), rnd.randrange(0, 0x60)); rb = (rnd.randrange(0x80, 256), rnd.randrange(0, 0x60))
    blk = [rnd.getrandbits(32) for _ in range(6)]; itb = rnd.randrange(0, 36)
    u = mk(); u.mem_write(S, bytes(s)); u.mem_write(AST, bytes(a)); u.mem_write(BLK, struct.pack('<6I', *blk)); u.mem_write(INITTB, bytes([itb]))
    u.mem_write(RECA + 4, bytes(ra)); u.mem_write(RECB + 4, bytes(rb))
    try: log = run(u, key, mask, ext, ctr)
    except UcError as e:
        print('skip', n, e); continue
    so = bytes(u.mem_read(S, N)); ao = bytes(u.mem_read(AST, 0x20))
    mode = 'C' if (kind == 'cancel' or (kind in ('run',) and (mask >> 2) & 1)) else 'E'
    o.write('AUTO %c %x %s %s %x %x %s %s %s %s %x | %s %s %s\n' % (mode, key, hx(s), hx(a), mask, ctr, ''.join('%02x%02x' % p for p in ext), '%02x%02x' % ra, '%02x%02x' % rb,
            ' '.join('%x' % x for x in blk), itb, hx(so), hx(ao), ';'.join(log) if log else '-'))
    ncase += 1
print('cases', ncase)
