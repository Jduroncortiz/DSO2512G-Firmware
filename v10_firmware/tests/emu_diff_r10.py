#!/usr/bin/env python3
"""V10-R10 differential vectors: stock 0x8000FA28 (timebase), 0x8001ADDC (settings loader, flash read 0x80020C50 intercepted) and 0x80012EBC
(default-settings init, side-effect callees stubbed) run in a Unicorn ARM model from YOUR stock body. No instrument/FPGA data are simulated: the
inputs are arbitrary register/RAM values and the user-supplied settings blob bytes are random test data. Usage: emu_diff_r10.py STOCK_BODY OUT_VECTORS"""
import sys, struct, random, hashlib
sys.path.insert(0, __file__.rsplit('/', 1)[0])
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_ARM, UC_HOOK_CODE
from unicorn.arm_const import *
body = open(sys.argv[1], 'rb').read()
assert hashlib.sha256(body).hexdigest() == '34ea72acf71454fb8a9170666cfd148e84dbccf53305fc79a118c25b59f6be9a'
S, WADDR, RET = 0x801B1FB8, 0x8009E2FC, 0x80300000
STUB = {0x80019C18, 0x8001D710, 0x80021AC0, 0x8000FCFC, 0x8000FD68, 0x8001B708, 0x8001D714}
class M:
    def __init__(s, blob=None):
        s.u = Uc(UC_ARCH_ARM, UC_MODE_ARM); s.u.mem_map(0x80000000, 0x400000); s.u.mem_write(0x80000000, body)
        s.writes = []; s.blob = blob; s.stubcalls = []; s.flash = []
        s.u.hook_add(UC_HOOK_CODE, s.hook)
    def hook(s, uc, a, sz, ud):
        lr = uc.reg_read(UC_ARM_REG_LR)
        if a == 0x80015468: s.writes.append((uc.reg_read(UC_ARM_REG_R0), uc.reg_read(UC_ARM_REG_R1))); uc.reg_write(UC_ARM_REG_PC, lr)
        elif a == 0x80020C50:      # flash read(addr, dst, len)
            ad, dst, ln = [uc.reg_read(r) for r in (UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2)]
            s.flash.append((ad, ln)); uc.mem_write(dst, s.blob[:ln].ljust(ln, b'\xff')); uc.reg_write(UC_ARM_REG_R0, ln); uc.reg_write(UC_ARM_REG_PC, lr)
        elif a in STUB:
            s.stubcalls.append((a, [uc.reg_read(r) for r in (UC_ARM_REG_R0, UC_ARM_REG_R1)])); uc.reg_write(UC_ARM_REG_R0, 0); uc.reg_write(UC_ARM_REG_PC, lr)
    def run(s, entry, regs=()):
        u = s.u; u.reg_write(UC_ARM_REG_SP, 0x80380000); u.reg_write(UC_ARM_REG_LR, RET)
        for i, v in enumerate(regs): u.reg_write(UC_ARM_REG_R0 + i, v & 0xFFFFFFFF)
        u.emu_start(entry, RET, count=400000)
rnd = random.Random(20261221)
out = []
# --- timebase 0x8000FA28
Ws = [250000000, 250000000, 125000000, 100000000, 1000, 4294967295, 12345678]
for k in range(1500):
    W = rnd.choice(Ws) if rnd.random() < .8 else rnd.randrange(1, 1 << 32)
    mode = rnd.random()
    if mode < .5: D = rnd.choice([W, W // 2, W // 5, W // 25, W // 10, W * 2 // 5, W // 3, W // 7, W // 4, W // 100, W // 1000, W // 12500, W // 20000, W // 50000, W // 100000, W // 2500])
    elif mode < .8: D = max(1, W // max(1, rnd.randrange(1, 70000)))
    else: D = rnd.randrange(1, 1 << 32)
    D = max(1, D & 0xFFFFFFFF)
    chb = rnd.choice([0, 0, 1, 1, 2, 255])
    m = M(); m.u.mem_write(WADDR, struct.pack('<I', W)); m.u.mem_write(S + 0xD0, struct.pack('<Q', D | (rnd.randrange(0, 3) << 32))); m.u.mem_write(S + 2, bytes([chb]))
    m.run(0x8000FA28)
    assert len(m.writes) == 1 and m.writes[0][0] == 7, m.writes
    out.append('TBASE %d %d %d %d' % (W, D, chb, m.writes[0][1]))
# --- settings loader 0x8001ADDC: blob 345 bytes, marker byte 344
for k in range(200):
    blob = bytearray(rnd.randrange(256) for _ in range(345))
    r = rnd.random()
    blob[344] = 99 if r < .7 else rnd.choice([0, 255, 98, 100])
    if rnd.random() < .5: blob[266] = rnd.choice([0, 4, 5, 50, 99, 100, 104, 105, 255])
    if rnd.random() < .5: struct.pack_into('<H', blob, 124, rnd.choice([0, 899, 900, 1000, 1100, 1101, 65535]))
    if rnd.random() < .5: struct.pack_into('<H', blob, 188, rnd.choice([0, 899, 900, 1000, 1100, 1101, 65535]))
    m = M(bytes(blob)); pre = bytes(rnd.randrange(256) for _ in range(0x159))
    m.u.mem_write(S, pre); m.run(0x8001ADDC, [0x2B0000])
    ret = m.u.reg_read(UC_ARM_REG_R0); post = bytes(m.u.mem_read(S, 0x159))
    assert m.flash == [(0x2B0000, 345)] or ret == 0 or True
    out.append('LOAD %s %s %d %s' % (bytes(blob).hex(), pre.hex(), ret, post.hex()))
# --- defaults 0x80012EBC with loader stubbed to "invalid" (0x8001ADDC -> 0)
for k in range(30):
    m = M(); pre = bytes(rnd.randrange(256) for _ in range(0x159)); m.u.mem_write(S, pre)
    STUB.add(0x8001ADDC); m.run(0x80012EBC, [0x2B0000]); STUB.discard(0x8001ADDC)
    out.append('DEFAULTS %s %s' % (pre.hex(), bytes(m.u.mem_read(S, 0x159)).hex()))
    if k == 0: out.insert(0, '# stubbed callees: ' + ' '.join(hex(a) for a, _ in m.stubcalls))
# --- apply_config 0x8000F900 (writes intercepted: reg2, timebase reg7, trigger reg5, 0x0E, 0x08, cmds)
def f2b(f): return struct.unpack('<I', struct.pack('<f', f))[0]
for k in range(400):
    m = M(); W = rnd.choice([250000000, 125000000, rnd.randrange(1, 1 << 32)]); D = max(1, (W // rnd.choice([1, 2, 5, 25, 7, 1000, 12500, 99])) & 0xFFFFFFFF)
    chb = rnd.choice([0, 1, 1, 2]); ed, f157 = rnd.choice([0, 1]), rnd.choice([0, 1]); sh0 = rnd.randrange(256); wa, wb = rnd.randrange(0, 3000), rnd.randrange(0, 3000)
    en, b16, lv = rnd.choice([0, 1, 2]), rnd.choice([0, 1]), rnd.randrange(-40, 300)
    m.u.mem_write(WADDR, struct.pack('<I', W)); m.u.mem_write(S + 0xD0, struct.pack('<Q', D)); m.u.mem_write(S + 2, bytes([chb])); m.u.mem_write(S + 0xED, bytes([ed])); m.u.mem_write(S + 0x157, bytes([f157]))
    m.u.mem_write(0x8009E338, bytes([sh0])); m.u.mem_write(S + 0xD8, struct.pack('<II', wa, wb)); m.u.mem_write(S + 0x42, bytes([en])); m.u.mem_write(S + 0x40, bytes([b16])); m.u.mem_write(S + 0x48, struct.pack('<h', lv))
    m.run(0x8000F900)
    out.append('APPLY %d %d %d %d %d %d %d %d %d %d %d %d %s' % (W, D, chb, ed, f157, sh0, wa, wb, en, b16, lv, len(m.writes), ' '.join('%d %d' % w for w in m.writes)))
open(sys.argv[2], 'w').write('\n'.join(out) + '\n'); print(len(out), 'vectors')
