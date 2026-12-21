#!/usr/bin/env python3
"""R24: Unicorn runs of stock 0x8000F3F0 (frequency-counter read-out). Register reads (0x800153F4) return programmed numerical values; the debug print 0x8001D710 is a no-op stub.
Usage: emu_diff_r24_freq.py STOCK_BODY OUT"""
import sys, struct, random
from unicorn import *
from unicorn.arm_const import *
body = open(sys.argv[1], 'rb').read(); M = 0xFFFFFFFF; rnd = random.Random(2424); o = open(sys.argv[2], 'w')
def mk():
    u = Uc(UC_ARCH_ARM, UC_MODE_ARM); u.mem_map(0x80000000, 0x400000); u.mem_write(0x80000000, body); u.mem_map(0x80400000, 0x200000); return u
n = 0
for i in range(2500):
    r0f = rnd.choice([0, 0, 0, 8, 0x18]); cnt = rnd.choice([0, rnd.randrange(1, 1000), rnd.randrange(1, 10**6), rnd.randrange(1, 2**32), 1]); tc = rnd.choice([0, rnd.randrange(1, 100), rnd.randrange(1, 10**7), rnd.randrange(1, 2**32), 2**32 - 1])
    u = mk(); regs = {0xF: r0f, 0x18: cnt, 0x19: tc}
    def rd(uc, a, sz, ud):
        idx = uc.reg_read(UC_ARM_REG_R0); uc.reg_write(UC_ARM_REG_R0, regs.get(idx, 0)); uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))
    def nop(uc, a, sz, ud): uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))
    u.hook_add(UC_HOOK_CODE, rd, begin=0x800153F4, end=0x800153F4); u.hook_add(UC_HOOK_CODE, nop, begin=0x8001D710, end=0x8001D710)
    u.mem_write(0x80400000, b'\xEE' * 8); u.reg_write(UC_ARM_REG_R0, 0x80400000); u.reg_write(UC_ARM_REG_SP, 0x80380000); u.reg_write(UC_ARM_REG_LR, 0x80300000)
    try: u.emu_start(0x8000F3F0, 0x80300000, count=2000000)
    except UcError: continue
    ret = u.reg_read(UC_ARM_REG_R0); out = struct.unpack('<Q', bytes(u.mem_read(0x80400000, 8)))[0]
    o.write('Q %d %d %d %d %d\n' % (r0f, cnt, tc, ret, out)); n += 1
print(n, 'cases')
