#!/usr/bin/env python3
"""V10-R13 differential vectors for the READ-ONLY SPI0 flash path and the calibration loader. Stock routines run in a Unicorn ARM model from the stock body.
MMIO is plain memory; only three scripted read values are supplied (controller reset-done bit, RX FIFO level = last byte count programmed, RX byte stream = a
fixed arithmetic pattern). No flash content and no instrument is simulated. Usage: emu_diff_r13_nvm.py STOCK_BODY OUT_VECTORS"""
import sys, struct, random, hashlib
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_ARM, UC_HOOK_CODE, UC_HOOK_MEM_WRITE, UC_HOOK_MEM_READ
from unicorn.arm_const import *
body = open(sys.argv[1], 'rb').read()
assert hashlib.sha256(body).hexdigest() == '34ea72acf71454fb8a9170666cfd148e84dbccf53305fc79a118c25b59f6be9a'
RET, CAL = 0x80300000, 0x801F1300
rnd = random.Random(20261224)
SPI = 0x01C05000
def pat(j): return (j * 37 + 11) & 0xFF
class M:
    def __init__(s):
        s.u = Uc(UC_ARCH_ARM, UC_MODE_ARM); s.u.mem_map(0x80000000, 0x400000); s.u.mem_write(0x80000000, body); s.u.mem_map(0x01C00000, 0x400000)
        s.w = []; s.bc = 0; s.rx = 0
        s.u.hook_add(UC_HOOK_MEM_WRITE, s.mw); s.u.hook_add(UC_HOOK_MEM_READ, s.mr)
    def mw(s, uc, acc, addr, size, val, ud):
        if 0x01C00000 <= addr < 0x01C40000:
            s.w.append((addr, val & ((1 << 8 * size) - 1), size))
            if addr == SPI + 0x30: s.bc = val & 0xFFFFFFFF
    def mr(self, uc, acc, addr, size, val, ud):
        if addr == SPI + 4: uc.mem_write(addr, struct.pack('<I', 3))
        elif addr == SPI + 0x1C: uc.mem_write(addr, struct.pack('<I', self.bc & 0xFF))
        elif addr == SPI + 0x300: uc.mem_write(addr, bytes([pat(self.rx)])); self.rx += 1
    def run(s, pc, regs=(), n=3000000):
        s.u.reg_write(UC_ARM_REG_SP, 0x80380000); s.u.reg_write(UC_ARM_REG_LR, RET)
        for i, v in enumerate(regs): s.u.reg_write(UC_ARM_REG_R0 + i, v)
        s.u.emu_start(pc, RET, count=n)
def fmt(w): return ' '.join('%x:%x:%d' % e for e in w)
out = []
m = M(); m.run(0x8001C9E8, (0, 0, 0, 0)); out.append('INIT %d %s' % (len(m.w), fmt(m.w)))      # r3 = 0: the pull value used by stock is caller dependent (U)
for k in range(60):
    addr = rnd.choice([0x2B0000, 0x2B1000, rnd.randrange(0x400000), 0, 0x3FFFFF - 7]); ln = rnd.choice([1, 2, 63, 64, 65, 128, 142, 345, 346, rnd.randrange(1, 400)])
    if addr + ln > 0x400000: ln = 0x400000 - addr
    m = M(); m.u.mem_map(0x80400000, 0x4000); m.run(0x8001C9E8, (0, 0, 0, 0)); m.w = []; m.bc = 0; m.rx = 0; m.u.mem_write(0x8009E2C4, b'\0'); m.run(0x80020C50, (addr, 0x80400000, ln))
    got = bytes(m.u.mem_read(0x80400000, ln)); assert got == bytes(pat(j) for j in range(4, 4 + ln)), (addr, ln)
    out.append('READ %d %d %d %s' % (addr, ln, len(m.w), fmt(m.w)))
# --- calibration loader 0x8001AEE8 with the SPI read replaced by a recording stub that supplies arbitrary record bytes
for k in range(600):
    rec = bytearray(rnd.randrange(256) for _ in range(0x8E))
    g = rnd.choice([1000, rnd.randrange(500, 1501), rnd.randrange(0, 2000), rnd.randrange(2**32), 499, 500, 1500, 1501])
    rec[0x7E:0x80] = struct.pack('<H', g & 0xFFFF); rec[0x80:0x82] = struct.pack('<H', g >> 16)
    prior = bytes(rnd.randrange(256) for _ in range(0x90)); m = M(); seen = []
    m.u.mem_write(CAL, prior)
    def hk(uc, a, sz, ud, rec=rec, seen=seen):
        if a == 0x80020C50:
            seen.append((uc.reg_read(UC_ARM_REG_R0), uc.reg_read(UC_ARM_REG_R2))); uc.mem_write(uc.reg_read(UC_ARM_REG_R1), bytes(rec)); uc.reg_write(UC_ARM_REG_R0, 0x8E); uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))
    m.u.hook_add(UC_HOOK_CODE, hk); m.run(0x8001AEE8)
    assert seen == [(0x2B1000, 0x8E)], seen
    out.append('CAL %s %s %s' % (prior.hex(), bytes(rec).hex(), bytes(m.u.mem_read(CAL, 0x90)).hex()))
open(sys.argv[2], 'w').write('\n'.join(out) + '\n'); print(len(out), 'vectors')
