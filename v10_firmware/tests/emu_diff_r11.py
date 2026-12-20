#!/usr/bin/env python3
"""V10-R11 differential vectors: stock 0x800070F8 (sampling-parameter derivation) executed in a Unicorn ARM model from YOUR stock body; only the debug
print 0x8001D710 and the UI popup 0x80019C18 are stubbed (recorded). Inputs are arbitrary settings-image bytes / RAM words (no instrument data).
Usage: emu_diff_r11.py STOCK_BODY OUT_VECTORS"""
import sys, struct, random, hashlib
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_ARM, UC_HOOK_CODE, UcError
from unicorn.arm_const import *
body = open(sys.argv[1], 'rb').read()
assert hashlib.sha256(body).hexdigest() == '34ea72acf71454fb8a9170666cfd148e84dbccf53305fc79a118c25b59f6be9a'
S, RB, RET = 0x801B1FB8, 0x8009E2F8, 0x80300000
class M:
    def __init__(s):
        s.u = Uc(UC_ARCH_ARM, UC_MODE_ARM); s.u.mem_map(0x80000000, 0x400000); s.u.mem_write(0x80000000, body); s.popup = 0
        s.u.hook_add(UC_HOOK_CODE, s.hook)
    def hook(s, uc, a, sz, ud):
        if a in (0x8001D710, 0x80019C18):
            if a == 0x80019C18 and uc.reg_read(UC_ARM_REG_R0) == 0x80007848: s.popup = 1
            uc.reg_write(UC_ARM_REG_R0, 0); uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))
rnd = random.Random(20261222)
def i32(): return rnd.choice([0, 0, rnd.randrange(-200, 200), rnd.randrange(-40, 40), rnd.randrange(-2**31, 2**31)])
def s64(): return rnd.choice([0, 0, 0, rnd.randrange(-10**4, 10**4), rnd.randrange(0, 10**9), rnd.randrange(-10**12, 10**12), rnd.randrange(-2**62, 2**62)])
out = []
for k in range(3000):
    img = bytearray(rnd.randrange(256) for _ in range(0x159))
    def pb(o, v): img[o] = v & 255
    def p32(o, v): img[o:o+4] = struct.pack('<I', v & 0xFFFFFFFF)
    def p64(o, v): img[o:o+8] = struct.pack('<Q', v & (2**64 - 1))
    pb(0, rnd.choice([0, 1, 1, 2])); pb(2, rnd.choice([0, 0, 1, 1, 2]))
    pb(0x14, rnd.choice([rnd.randrange(0, 36), rnd.randrange(0, 36), rnd.randrange(8, 20), rnd.randrange(24, 36)])); pb(0x4A, rnd.randrange(0, 14)); pb(0x8C, rnd.randrange(0, 14))
    p32(0x50, i32()); p32(0x94, i32()); p64(0x60, s64() % 20000 - 10000 if rnd.random() < .7 else s64()); p64(0xA0, s64() % 20000 - 10000 if rnd.random() < .7 else s64())
    p64(0x20, rnd.choice([0, 0, s64()])); p64(0x28, rnd.choice([0, 0, s64()])); p64(0x148, rnd.choice([0, s64()])); p32(0x44, i32()); p64(0xD0, rnd.choice([0, rnd.randrange(1, 250000001), rnd.randrange(0, 2**33)]))
    for o in (0x40, 0x41, 0xED, 0xEE, 0xF7, 0xF9, 0x150, 0x11D, 0x11E): pb(o, rnd.choice([0, 1, 1]))
    clk = rnd.choice([250000000, 250000000, 125000000, rnd.randrange(1, 2**32)]); w = rnd.choice([(0x10000, 60000, 20000, 13), (32768, 30000, 10000, 12), tuple(rnd.randrange(0, 70000) for _ in range(3)) + (rnd.randrange(0, 40),)])
    m = M(); m.u.mem_write(S, bytes(img)); m.u.mem_write(RB + 4, struct.pack('<IIIII', clk, *w))
    st = 0
    try:
        m.u.reg_write(UC_ARM_REG_SP, 0x80380000); m.u.reg_write(UC_ARM_REG_LR, RET); m.u.emu_start(0x800070F8, RET, count=300000)
    except UcError:
        st = 1
    if st == 0 and m.u.reg_read(UC_ARM_REG_PC) != RET: st = 1
    post = bytes(m.u.mem_read(S, 0x159)); ram = struct.unpack('<IIIII', bytes(m.u.mem_read(RB + 4, 20)))
    out.append('DERIVE %s %d %d %d %d %d %d %s %d %d %d %d %d %d' % (bytes(img).hex(), clk, *w, st, m.popup, post.hex() if st == 0 else '-', *ram[1:], ram[0]) if False else
               'DERIVE %s %d %d %d %d %d %d %d %s %d %d %d %d' % (bytes(img).hex(), clk, *w, st, m.popup, post.hex() if st == 0 else '-', ram[1], ram[2], ram[3], ram[4]))
# --- CHAIN: stock 0x8001D714(255) end-to-end (derive + key-handler pre/post steps); FPGA-touching callees stubbed and recorded
CST = {0x8001D710, 0x80019C18, 0x8000F9B0, 0x80008BA0, 0x800095FC}
class MC(M):
    def __init__(s):
        super().__init__(); s.u.mem_map(0x01C00000, 0x400000); s.fw = []; s.skipped = []
    def hook(s, uc, a, sz, ud):
        if a == 0x80015468: s.fw.append(uc.reg_read(UC_ARM_REG_R0)); uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))
        elif a in CST: s.skipped.append(a); uc.reg_write(UC_ARM_REG_R0, 0); uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))
for k in range(1500):
    img = bytearray(rnd.randrange(256) for _ in range(0x159))
    def pb(o, v): img[o] = v & 255
    def p32(o, v): img[o:o+4] = struct.pack('<I', v & 0xFFFFFFFF)
    def p64(o, v): img[o:o+8] = struct.pack('<Q', v & (2**64 - 1))
    pb(1, rnd.choice([1, 1, 1, 4, 5, 0, 2])); pb(0, rnd.choice([0, 1, 1, 2])); pb(2, rnd.choice([0, 0, 1, 1, 2]))
    pb(0x14, rnd.randrange(0, 36)); pb(0x4A, rnd.randrange(0, 14)); pb(0x8C, rnd.randrange(0, 14)); p32(0x50, i32()); p32(0x94, i32())
    p64(0x60, rnd.randrange(-10**4, 10**4)); p64(0xA0, rnd.randrange(-10**4, 10**4)); p64(0x20, rnd.choice([0, 0, s64() % 10**9])); p64(0x28, rnd.choice([0, 0, s64() % 10**9])); p64(0x148, rnd.choice([0, s64() % 10**9])); p32(0x44, i32())
    p64(0xD0, rnd.randrange(0, 250000001))
    for o in (0x40, 0x41, 0xED, 0xEE, 0xF7, 0xF9, 0x150, 0x11D, 0x11E, 0x12E): pb(o, rnd.choice([0, 1, 1]))
    m = MC(); m.u.mem_write(S, bytes(img)); m.u.mem_write(RB + 4, struct.pack('<IIIII', 250000000, 0x10000, 60000, 20000, 13))
    st = 0
    try:
        m.u.reg_write(UC_ARM_REG_SP, 0x80380000); m.u.reg_write(UC_ARM_REG_LR, RET); m.u.reg_write(UC_ARM_REG_R0, 255); m.u.emu_start(0x8001D714, RET, count=600000)
    except UcError:
        st = 1
    if st == 0 and m.u.reg_read(UC_ARM_REG_PC) != RET: st = 1
    post = bytes(m.u.mem_read(S, 0x159)); ram = struct.unpack('<IIIII', bytes(m.u.mem_read(RB + 4, 20)))
    out.append('CHAIN %s %d %s %d %d %d %d %d' % (bytes(img).hex(), st, post.hex() if st == 0 else '-', ram[1], ram[2], ram[3], ram[4], len(m.fw)))
open(sys.argv[2], 'w').write('\n'.join(out) + '\n'); print(len(out), 'vectors; stock-fault:', sum(1 for l in out if l.split()[8] == '1'))
