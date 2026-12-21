#!/usr/bin/env python3
"""R19: run stock platform routines under Unicorn and write vectors for tests/test_r19_platform_host.c.
CPU clock 0x80003254(408 MHz), MMU table builder 0x8001D5DC (CP15 helpers stubbed, table hashed), LRADC init 0x80014BC0, watchdog 0x800047C4 / 0x800047F8.
Usage: emu_diff_r19_platform.py STOCK_BODY OUT_VECTORS"""
import sys, struct
from unicorn import *
from unicorn.arm_const import *
body = open(sys.argv[1], 'rb').read()
def mk():
    u = Uc(UC_ARCH_ARM, UC_MODE_ARM); u.mem_map(0x80000000, 0x400000); u.mem_write(0x80000000, body); u.mem_map(0x80400000, 0x200000)
    for base in (0x01C20000, 0x01C23000): u.mem_map(base, 0x1000)
    return u
def rec(u, lo, hi):
    log = []
    u.hook_add(UC_HOOK_MEM_WRITE, lambda uc, a, addr, sz, val, ud: log.append((addr, val & 0xFFFFFFFF)), begin=lo, end=hi)
    return log
def call(u, pc, args, stop=0x80300000, count=5000000):
    for i, v in enumerate(args): u.reg_write(UC_ARM_REG_R0 + i, v)
    u.reg_write(UC_ARM_REG_SP, 0x80380000); u.reg_write(UC_ARM_REG_LR, stop); u.emu_start(pc, stop, count=count)
o = open(sys.argv[2], 'w')
# clock: PLL_CPU initial register values (lock bit set, as hardware reports once the PLL runs)
for init in (0x00000000, 0x90001000, 0x80001400, 0x90003100):
    u = mk(); u.mem_write(0x01C20000, struct.pack('<I', init)); log = rec(u, 0x01C20000, 0x01C20FFF); call(u, 0x80003254, [408000000])
    o.write('CLK %08x %s\n' % (init, ' '.join('%08x:%08x' % w for w in log)))
# LRADC init
for init in (0, 0x00C00000, 0xFFFFFFFF, 0x12345678):
    u = mk(); u.mem_write(0x01C23400, struct.pack('<I', init)); log = rec(u, 0x01C23000, 0x01C23FFF); call(u, 0x80014BC0, [])
    o.write('LRADC %08x %s\n' % (init, ' '.join('%08x:%08x' % w for w in log)))
# watchdog enable(0xB) and feed
for init in ((0, 0, 0), (0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF), (0x14AF, 3, 0x20)):
    u = mk(); u.mem_write(0x01C20CB0, struct.pack('<III', *init)); log = rec(u, 0x01C20000, 0x01C20FFF); call(u, 0x800047C4, [0xB])
    o.write('WDEN %08x %08x %08x %s\n' % (init + (' '.join('%08x:%08x' % w for w in log),)))
u = mk(); log = rec(u, 0x01C20000, 0x01C20FFF); u.mem_write(0x01C20CB0, struct.pack('<I', 0)); call(u, 0x800047F8, [])
o.write('WDFEED 0 %s\n' % (' '.join('%08x:%08x' % w for w in log)))
# MMU table: stub the CP15 helper calls, run the table builder body and dump the 4096-entry table at 0x800A0000
u = mk(); order = []
def stub(uc, a, sz, ud): order.append((a, uc.reg_read(UC_ARM_REG_R0))); uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))
for a in (0x8000576C, 0x80005758, 0x80005718, 0x80005738, 0x80005720, 0x80005700): u.hook_add(UC_HOOK_CODE, stub, begin=a, end=a)
call(u, 0x8001D5DC, [], count=50000000)
t = struct.unpack('<4096I', bytes(u.mem_read(0x800A0000, 0x4000)))
o.write('MMU_ORDER %s\n' % ' '.join('%08x:%x' % x for x in order))
o.write('MMU %d %s\n' % (len(t), ' '.join('%d:%08x' % (i, t[i]) for i in (0, 1, 0x7FF, 0x800, 0x801, 0x81F, 0x820, 0xFFF))))
h = 0xcbf29ce484222325
for w in t:
    for b in struct.pack('<I', w): h = ((h ^ b) * 0x100000001b3) & (2**64 - 1)
o.write('MMUHASH %016x\n' % h)
