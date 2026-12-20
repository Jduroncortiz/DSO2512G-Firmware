#!/usr/bin/env python3
"""V10-R15 differential vectors for the main-scope key handler 0x80013520 (keys 0xF RUN/STOP, 3 SINGLE, 9, 5 channel select, 0x85 long-5), executed in the Unicorn ARM model.
Settings image 0x801B1FB8 (0x158 bytes) is random with biased fields; derive 0x800070F8, bit-17 writer 0x80012678 and the popup 0x80019C18 are recording stubs.
Usage: emu_diff_r15_mainkey.py STOCK_BODY OUT"""
import sys, random, hashlib
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_ARM, UC_HOOK_CODE
from unicorn.arm_const import *
body = open(sys.argv[1], 'rb').read()
assert hashlib.sha256(body).hexdigest() == '34ea72acf71454fb8a9170666cfd148e84dbccf53305fc79a118c25b59f6be9a'
S, RET, N = 0x801B1FB8, 0x80300000, 0x158
rnd = random.Random(20261227)
def run(key, img):
    u = Uc(UC_ARCH_ARM, UC_MODE_ARM); u.mem_map(0x80000000, 0x400000); u.mem_write(0x80000000, body); u.mem_map(0x80400000, 0x200000)
    u.mem_write(S, bytes(img)); log = []
    def code(uc, a, sz, ud):
        if a == 0x800070F8: log.append('D'); uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))
        elif a == 0x80012678: log.append('B%d' % (1 if uc.reg_read(UC_ARM_REG_R0) else 0)); uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))
        elif a == 0x80019C18: log.append('P%x' % uc.reg_read(UC_ARM_REG_R0)); uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))
        elif a == 0x8001D714: log.append('Q'); uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))
    u.hook_add(UC_HOOK_CODE, code)
    u.reg_write(UC_ARM_REG_R0, key); u.reg_write(UC_ARM_REG_SP, 0x80380000); u.reg_write(UC_ARM_REG_LR, RET); u.emu_start(0x80013520, RET, count=100000)
    return bytes(u.mem_read(S, N)), ' '.join(log) or '-'
def mkimg():
    img = bytearray(rnd.getrandbits(8) for _ in range(N))
    img[0] = rnd.choice([0, 1, 2]); img[1] = rnd.choice([1, 1, 1, 4, 5, 2, 3]); img[2] = rnd.choice([0, 1, 1]); img[0xED] = rnd.choice([0, 0, 1]); img[0xF9] = rnd.choice([0, 0, 1])
    img[0x131] = rnd.choice([0, 0, 1, 2]); img[0x40] = rnd.choice([0, 1]); img[0x43] = rnd.choice([0, 1]); img[0x74] = rnd.choice([0, 1, 2]); img[0xB4] = rnd.choice([0, 1, 2]); img[0x14] = rnd.choice([2, 3, 4, 10, 30])
    img[0x12E] = rnd.choice([0, 1]); img[0x130] = rnd.choice([0, 1])
    tb = rnd.choice([1, 2, 5, 10, 1000, 100000, 199999999, 200000000, 500000000, 5 * 10 ** 11])
    img[0x18:0x20] = tb.to_bytes(8, 'little')
    for off in (0x20, 0x28, 0x58, 0x98, 0x60, 0xA0):
        v = rnd.choice([0, 1, -1, rnd.randrange(-10 ** 9, 10 ** 9), rnd.randrange(-10 ** 13, 10 ** 13)]) & (2 ** 64 - 1); img[off:off + 8] = v.to_bytes(8, 'little')
    for off in (0x4C, 0x90):
        img[off:off + 4] = rnd.choice([500, 1000, 100000, 10000000, rnd.randrange(-2 ** 31, 2 ** 31) & 0xFFFFFFFF]).to_bytes(4, 'little')
    return img
out = []
keys = [0xF, 3, 9, 5, 0x85, 2, 0x10, 0x11, 4, 0xB, 0xC, 0xD]
for v in range(500):
    img = mkimg(); key = rnd.choice(keys[:5] * 3 + keys[5:])
    fin, log = run(key, img)
    out.append('MK %d %s %s %s' % (key, bytes(img).hex(), fin.hex(), log))
open(sys.argv[2], 'w').write('\n'.join(out) + '\n'); print(len(out), 'vectors')
