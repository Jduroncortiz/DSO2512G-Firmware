#!/usr/bin/env python3
"""FW-DEV-02: Unicorn runs of stock key handler 0x8001425C (logical keys 6 and 8: horizontal position / zoom pan; 12/13 = timebase, not covered here).
Popup 0x80019C18 and 0x80019B18 are stubbed (recorded). Everything else, including the 64-bit division helper 0x800005D0, executes from the stock body.
Usage: emu_diff_r25_hpos.py STOCK_BODY OUT   (OUT is a private vector file, git-ignored)"""
import sys, struct, random
from unicorn import *
from unicorn.arm_const import *
body = open(sys.argv[1], 'rb').read(); S = 0x801B1FB8; G = 0x8009E318; N = 0x160; TAB = 0x8002BBE8
def mk():
    u = Uc(UC_ARCH_ARM, UC_MODE_ARM); u.mem_map(0x80000000, 0x400000); u.mem_write(0x80000000, body); u.mem_map(0x80400000, 0x200000); return u
def run(u, key):
    log = []
    def stub(uc, a, sz, ud):
        log.append((a, uc.reg_read(UC_ARM_REG_R0), uc.reg_read(UC_ARM_REG_R1)))
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))
    for a in (0x80019C18, 0x80019B18): u.hook_add(UC_HOOK_CODE, stub, begin=a, end=a)
    u.reg_write(UC_ARM_REG_R0, key); u.reg_write(UC_ARM_REG_SP, 0x80380000); u.reg_write(UC_ARM_REG_LR, 0x80300000)
    u.emu_start(0x8001425C, 0x80300000, count=300000)
    return log
def hx(b): return bytes(b).hex()
tab = [struct.unpack('<I', body[TAB - 0x80000000 + 8 * i:TAB - 0x80000000 + 8 * i + 4])[0] for i in range(40)]
rnd = random.Random(25); o = open(sys.argv[2], 'w')
for n in range(1500):
    u = mk(); s = bytearray(rnd.getrandbits(8) for _ in range(N))
    for off in (0xF9, 0x10C, 0x10D): s[off] = 0 if rnd.random() < 0.93 else 1
    s[0xED] = 0 if rnd.random() < 0.8 else 1
    s[0] = rnd.choice([0, 1, 1, 2]); s[0x140] = rnd.choice([0, 0, 1]); s[0x145] = rnd.choice([0, 1, 1])
    zi = rnd.randrange(3, 30); mi = min(35, zi + rnd.randrange(0, 8)) if rnd.random() < 0.85 else rnd.randrange(0, 36)
    s[0x14] = mi; s[0x144] = zi
    mtb = tab[mi]; struct.pack_into('<Q', s, 0x18, mtb)
    rate = rnd.choice([10 ** 9, 2 * 10 ** 9, 250 * 10 ** 6, 10 ** 8, rnd.randrange(10 ** 6, 2 * 10 ** 9)]); struct.pack_into('<Q', s, 0xD0, rate)
    struct.pack_into('<Q', s, 8, rnd.choice([4000, 3000, 6000, 1000, rnd.randrange(100, 20000)]))
    lim0 = rnd.choice([0, 0, 1]);
    struct.pack_into('<q', s, 0x20, 0 if lim0 else rnd.randrange(-6 * mtb * 1000, 6 * mtb * 1000 + 1))
    struct.pack_into('<q', s, 0x28, 0 if lim0 else rnd.randrange(-6 * mtb * 1000, 6 * mtb * 1000 + 1))
    struct.pack_into('<q', s, 0x148, rnd.choice([0, rnd.randrange(-6 * mtb * 1000, 6 * mtb * 1000 + 1)]))
    mirror = rnd.choice([mtb, mtb, rnd.randrange(0, 10 ** 6)])
    key = rnd.choice([6, 8])
    u.mem_write(S, bytes(s)); u.mem_write(G, struct.pack('<2I', 0, 0)); u.mem_write(0x8009E320, struct.pack('<2I', mirror, 0x55))
    log = run(u, key)
    so = bytes(u.mem_read(S, N)); go = struct.unpack('<2I', bytes(u.mem_read(0x8009E320, 8)))
    o.write('HPOS %d %s %x | %s %x %x | %s\n' % (key, hx(s), mirror, hx(so), go[0], go[1], ';'.join('%x:%x' % (l[0], l[1]) for l in log)))
