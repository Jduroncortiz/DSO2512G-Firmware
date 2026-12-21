#!/usr/bin/env python3
"""R20: Unicorn runs of stock 0x8002239C (zoom key) and 0x80008430 (AUTO timebase stage); writes vectors for tests/test_r20_zoomauto_host.c.
Stubbed (recorded, not executed): 0x8001D714 refresh, 0x80019C18 popup, 0x8000FC58, 0x8000F238, 0x80003E0C timer set, 0x80001960 timer expired, 0x8000F3D8 counter read.
Usage: emu_diff_r20_zoomauto.py STOCK_BODY OUT"""
import sys, struct, random
from unicorn import *
from unicorn.arm_const import *
body = open(sys.argv[1], 'rb').read(); S = 0x801B1FB8; BLK = 0x8009E318; AST = 0x8009E3A0; N = 0x160
def mk():
    u = Uc(UC_ARCH_ARM, UC_MODE_ARM); u.mem_map(0x80000000, 0x400000); u.mem_write(0x80000000, body); u.mem_map(0x80400000, 0x200000); return u
def run(u, pc, r0, stubs, count=200000):
    log = []
    def stub(uc, a, sz, ud):
        log.append((hex(a), uc.reg_read(UC_ARM_REG_R0), uc.reg_read(UC_ARM_REG_R1)))
        if a == 0x80003E0C: log[-1] = (hex(a), uc.reg_read(UC_ARM_REG_R1), 0)
        if a == 0x80001960: uc.reg_write(UC_ARM_REG_R0, stubs.get('expired', 0))
        if a == 0x8000F3D8: uc.mem_write(uc.reg_read(UC_ARM_REG_R0), struct.pack('<I', stubs.get('ctr', 0)))
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))
    for a in (0x8001D714, 0x80019C18, 0x8000FC58, 0x8000F238, 0x80003E0C, 0x80001960, 0x8000F3D8): u.hook_add(UC_HOOK_CODE, stub, begin=a, end=a)
    u.reg_write(UC_ARM_REG_R0, r0); u.reg_write(UC_ARM_REG_SP, 0x80380000); u.reg_write(UC_ARM_REG_LR, 0x80300000); u.emu_start(pc, 0x80300000, count=count)
    return u.reg_read(UC_ARM_REG_R0), log
def hx(b): return bytes(b).hex()
rnd = random.Random(20); o = open(sys.argv[2], 'w')
for n in range(300):
    u = mk(); s = bytearray(rnd.getrandbits(8) for _ in range(N))
    for off in (0xF9, 0x10D, 0x10E, 0x13B): s[off] = 0 if rnd.random() < 0.8 else rnd.randrange(1, 3)
    s[0xED] = 0 if rnd.random() < 0.8 else 1; s[0] = rnd.randrange(0, 4); s[0x145] = 0 if rnd.random() < 0.6 else rnd.randrange(1, 3); s[0x14] = rnd.randrange(0, 36)
    blk = [rnd.getrandbits(32) for _ in range(6)]; blk[3] = rnd.choice([rnd.randrange(0, 40), 0xB, 0xC, 0x18, 0x19])
    key = 0x8D if rnd.random() < 0.9 else rnd.choice([0x85, 0xD, 0xF, 0])
    u.mem_write(S, bytes(s)); u.mem_write(BLK, struct.pack('<6I', *blk))
    r, log = run(u, 0x8002239C, key, {})
    so = bytes(u.mem_read(S, N)); bo = struct.unpack('<6I', bytes(u.mem_read(BLK, 24)))
    o.write('ZOOM %x %s %s | %x %s %s %s\n' % (key, hx(s), ' '.join('%x' % x for x in blk), r, hx(so), ' '.join('%x' % x for x in bo), ';'.join(('%s:%x' % (l[0], l[1])) if l[0] == '0x8001d714' else l[0] for l in log)))
for n in range(300):
    u = mk(); s = bytearray(rnd.getrandbits(8) for _ in range(N)); st = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0]
    stt = rnd.choice([0, 1, 1, 1, 2]); a = bytearray(rnd.getrandbits(8) for _ in range(0x20)); a[4] = stt
    ctr = rnd.choice([0, 1, 2, rnd.randrange(2, 5000), rnd.randrange(5000, 2 ** 31), 0xFFFFFFFF, 200, 7])
    exp = rnd.randrange(0, 2)
    u.mem_write(S, bytes(s)); u.mem_write(AST, bytes(a))
    r, log = run(u, 0x80008430, 0, {'expired': exp, 'ctr': ctr})
    so = bytes(u.mem_read(S, N)); ao = bytes(u.mem_read(AST, 0x20))
    o.write('AUTO %x %x %s %s | %x %s %s %s\n' % (exp, ctr, hx(s), hx(a), r, hx(so), hx(ao), ';'.join(('%s:%x' % (l[0], l[1])) if l[0] == '0x8001d714' else l[0] for l in log)))
