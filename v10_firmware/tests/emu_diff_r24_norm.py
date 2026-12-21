#!/usr/bin/env python3
"""R24: Unicorn runs of the stock normal-sample display source 0x8001C42C (-> 0x80010720 s[0xEF]==0 branch). Only the FPGA transfer 0x8000F7DC is replaced by a logging stub (no data is
produced); the float helpers (0x8002361C, 0x8002348C) and the 64-bit divide run as stock code. Inputs are controlled numerical values. Usage: emu_diff_r24_norm.py STOCK_BODY OUT"""
import sys, struct, random
from unicorn import *
from unicorn.arm_const import *
body = open(sys.argv[1], 'rb').read(); S = 0x801B1FB8; ST = 0x8009E340; M = 0xFFFFFFFF
def mk():
    u = Uc(UC_ARCH_ARM, UC_MODE_ARM); u.mem_map(0x80000000, 0x400000); u.mem_write(0x80000000, body); u.mem_map(0x80400000, 0x200000); return u
def setw(u, a, v, n=4): u.mem_write(a, int(v & ((1 << (8 * n)) - 1)).to_bytes(n, 'little'))
rnd = random.Random(24); o = open(sys.argv[2], 'w'); ncase = 0
def f2b(f): return struct.unpack('<I', struct.pack('<f', f))[0]
for i in range(1500):
    u = mk(); u.mem_write(S, bytes(0x160))
    size = rnd.randrange(3000, 40000); head = rnd.randrange(size)
    s38 = rnd.choice([0, rnd.randrange(-9000, 9000), rnd.randrange(1, 90000), -rnd.randrange(1, 90000), 1000, -1000, 999, 1001])
    s2 = rnd.choice([0, 0, 1, 1, 2]); tgt = rnd.choice([rnd.randrange(1, 300), rnd.randrange(300, 1600), rnd.randrange(1600, 3200), rnd.randrange(3000, 7000), rnd.randrange(6000, 20000)])
    fm = tgt / 300.0 * rnd.choice([1.0, 1.0, 0.999, 1.0013]); fb = f2b(fm)
    setw(u, S + 0x10, size); setw(u, S + 0x38, s38, 8); setw(u, S + 0x44, head); setw(u, S + 2, s2, 1); setw(u, S + 0xE4, fb)
    log = []
    def fetch(uc, a, sz, ud):
        dst, start, count, chan = [uc.reg_read(r) for r in (UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3)]
        par = struct.unpack('<I', bytes(uc.mem_read(uc.reg_read(UC_ARM_REG_SP), 4)))[0]; log.append((dst, start, count, chan, par))
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))
    u.hook_add(UC_HOOK_CODE, fetch, begin=0x8000F7DC, end=0x8000F7DC)
    sp = 0x80380000; u.reg_write(UC_ARM_REG_SP, sp); u.reg_write(UC_ARM_REG_LR, 0x80300000)
    try: u.emu_start(0x8001C42C, 0x80300000, count=20000000)
    except UcError: continue
    adj0 = struct.unpack('<I', bytes(u.mem_read(ST, 4)))[0]
    o.write('N %d %d %d %d %d %d %s\n' % (s38, head, size, s2, fb, adj0, ';'.join('%d,%d,%d,%d,%d' % (d, a, c, ch, p) for d, a, c, ch, p in log))); ncase += 1
print(ncase, 'cases')
