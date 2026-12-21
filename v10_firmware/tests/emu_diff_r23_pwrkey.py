#!/usr/bin/env python3
"""R23: Unicorn runs of the stock PE11 key state machine 0x8001A1E4 (unmodified) with the timer check 0x80001960, the PE11 read 0x800097C0, the key scan 0x80012698 and the
beep/power-off calls stubbed and logged. Controlled isolated inputs for logic equivalence only. Usage: emu_diff_r23_pwrkey.py STOCK_BODY OUT"""
import sys, random
from unicorn import *
from unicorn.arm_const import *
body = open(sys.argv[1], 'rb').read(); BLK = 0x8009E2D8; S = 0x801B1FB8
rnd = random.Random(23); o = open(sys.argv[2], 'w')
for n in range(4000):
    u = Uc(UC_ARCH_ARM, UC_MODE_ARM); u.mem_map(0x80000000, 0x400000); u.mem_write(0x80000000, body); u.mem_map(0x80400000, 0x200000)
    st = rnd.randrange(0, 4); cnt = rnd.choice([0, 1, 2, 3, 28, 29, 30, 31, 88, 89, 90, 91, 92, rnd.randrange(256)]); ev = rnd.randrange(256); tick = int(rnd.random() < 0.9)
    pe = rnd.randrange(2); ok = rnd.randrange(2); s134 = rnd.choice([0, 0, 1, 7]); log = []
    u.mem_write(BLK + 3, bytes([st, cnt, ev])); u.mem_write(S + 0x134, bytes([s134]))
    def stub(uc, a, sz, ud):
        r0 = uc.reg_read(UC_ARM_REG_R0)
        if a == 0x80001960: uc.reg_write(UC_ARM_REG_R0, tick); log.append('T')
        elif a == 0x800097C0: uc.reg_write(UC_ARM_REG_R0, pe); log.append('P')
        elif a == 0x80012698: uc.reg_write(UC_ARM_REG_R0, ok); log.append('K')
        elif a == 0x80005F00: log.append('B%x' % r0)
        elif a in (0x8001B708, 0x8001D6F4, 0x80015208): log.append('X%x:%x' % (a & 0xFFFF, r0))
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))
    for a in (0x80001960, 0x800097C0, 0x80012698, 0x80005F00, 0x8001B708, 0x8001D6F4, 0x80015208): u.hook_add(UC_HOOK_CODE, stub, begin=a, end=a)
    u.reg_write(UC_ARM_REG_SP, 0x80380000); u.reg_write(UC_ARM_REG_LR, 0x80300000); u.emu_start(0x8001A1E4, 0x80300000, count=2000)
    r = bytes(u.mem_read(BLK + 3, 3)); o.write('%d %d %d %d %d %d %d %s %d %d %d %s\n' % (st, cnt, ev, tick, pe, ok, s134, ','.join(log) or '-', r[0], r[1], r[2], ''))
