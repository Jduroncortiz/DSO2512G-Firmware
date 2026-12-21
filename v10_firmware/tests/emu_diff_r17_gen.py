#!/usr/bin/env python3
"""R17: run stock 0x80021AC0 (table builder) and 0x8000FCFC (freq/duty) under Unicorn; write vectors for tests/test_r17_gen_host.c.
Usage: emu_diff_r17_gen.py STOCK_BODY OUT_VECTORS"""
import sys, struct
from unicorn import *
from unicorn.arm_const import *
body = open(sys.argv[1], 'rb').read()
S = 0x801B1FB8; RET = 0x80300000; SP0 = 0x80380000
def mk():
    u = Uc(UC_ARCH_ARM, UC_MODE_ARM); u.mem_map(0x80000000, 0x400000); u.mem_write(0x80000000, body); u.mem_map(0x80400000, 0x200000); return u
def table(typ, duty, amp):
    u = mk(); img = bytearray(0x160); struct.pack_into('<I', img, 0xFC, duty); struct.pack_into('<I', img, 0x104, amp); u.mem_write(S, bytes(img)); res = {}
    def hk(uc, a, sz, ud):
        if a == 0x8000FDBC:
            res['t'] = struct.unpack('<256H', bytes(uc.mem_read(uc.reg_read(UC_ARM_REG_R0), 512))); uc.emu_stop()
    u.hook_add(UC_HOOK_CODE, hk, begin=0x8000FDBC, end=0x8000FDC0)
    u.reg_write(UC_ARM_REG_R0, typ); u.reg_write(UC_ARM_REG_SP, SP0); u.reg_write(UC_ARM_REG_LR, RET)
    u.emu_start(0x80021AC0, RET, count=50000000); return res['t']
def fh(t):
    h = 0xcbf29ce484222325
    for b in struct.pack('<256H', *t): h = ((h ^ b) * 0x100000001b3) & (2**64 - 1)
    return h
def words(f, d):
    u = mk(); wr = []
    def hk(uc, a, sz, ud):
        wr.append((uc.reg_read(UC_ARM_REG_R0), uc.reg_read(UC_ARM_REG_R1))); uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))
    u.hook_add(UC_HOOK_CODE, hk, begin=0x80015468, end=0x8001546C)
    u.reg_write(UC_ARM_REG_R0, f); u.reg_write(UC_ARM_REG_R1, d); u.reg_write(UC_ARM_REG_SP, SP0); u.reg_write(UC_ARM_REG_LR, RET)
    u.emu_start(0x8000FCFC, RET, count=2000000); return wr
with open(sys.argv[2], 'w') as o:
    for t in range(6):
        for d in (10, 130, 500, 990):
            for a in (2510, 3010, 3000, 2500, 1): o.write('T %d %d %d %016x\n' % (t, d, a, fh(table(t, d, a))))
    o.write('T 255 500 2510 %016x\n' % fh(table(0xFF, 500, 2510)))
    for f in (1, 7, 100, 9999, 10000, 123456, 1000000, 20000000, 99999999, 100000000):
        for d in (10, 500, 990):
            w = words(f, d); assert [x[0] for x in w] == [0x10, 0x11], w
            o.write('W %d %d %d %d\n' % (f, d, w[0][1], w[1][1]))
