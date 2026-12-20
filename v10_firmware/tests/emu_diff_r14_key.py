#!/usr/bin/env python3
"""V10-R14 differential vectors for the front-panel key state machine 0x80012764 (+ scan 0x80012698, any-key 0x8000979C, PE11 0x800097C0, shift-out 0x80012934),
executed in the Unicorn ARM model. PD/PE read values are caller-chosen random stimuli (no instrument/key matrix is simulated); timer, delay and beeper are recording stubs.
Usage: emu_diff_r14_key.py STOCK_BODY OUT"""
import sys, struct, random, hashlib
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_ARM, UC_HOOK_CODE, UC_HOOK_MEM_READ, UC_HOOK_MEM_WRITE
from unicorn.arm_const import *
body = open(sys.argv[1], 'rb').read()
assert hashlib.sha256(body).hexdigest() == '34ea72acf71454fb8a9170666cfd148e84dbccf53305fc79a118c25b59f6be9a'
K, S, RET, PD, PE = 0x8009E2D8, 0x801B1FB8, 0x80300000, 0x01C2087C, 0x01C208A0
rnd = random.Random(20261226)
def one(ticks, init, pdv, pev):
    u = Uc(UC_ARCH_ARM, UC_MODE_ARM); u.mem_map(0x80000000, 0x400000); u.mem_write(0x80000000, body); u.mem_map(0x80400000, 0x200000); u.mem_map(0x01C20000, 0x1000)
    st, key, cnt, f6, cc, word, s1, s131, s140, seb, s142 = init
    u.mem_write(K, bytes([st, key, cnt, 0, 0, 0, f6, 0])); u.mem_write(K + 0xC, struct.pack('<I', cc)); u.mem_write(K + 8, struct.pack('<I', word))
    u.mem_write(S + 1, bytes([s1])); u.mem_write(S + 0x131, bytes([s131])); u.mem_write(S + 0x140, bytes([s140])); u.mem_write(S + 0xEB, bytes([seb])); u.mem_write(S + 0x142, bytes([s142]))
    log = {'w': [], 'beep': [], 'delay': 0, 'pdi': 0, 'pei': 0}
    def code(uc, a, sz, ud):
        if a == 0x80001960: uc.reg_write(UC_ARM_REG_R0, 1); uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))
        elif a == 0x8000A908: log['delay'] += 1; uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))
        elif a == 0x80005F00: log['beep'].append(uc.reg_read(UC_ARM_REG_R0)); uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))
    def mread(uc, acc, a, sz, v, ud):
        if a == PD: uc.mem_write(PD, struct.pack('<I', pdv[log['pdi']])); log['pdi'] += 1
        elif a == PE: uc.mem_write(PE, struct.pack('<I', pev[log['pei']])); log['pei'] += 1
    def mwrite(uc, acc, a, sz, v, ud):
        if a == PD: log['w'].append(v & 0xFFFFFFFF)
    u.hook_add(UC_HOOK_CODE, code); u.hook_add(UC_HOOK_MEM_READ, mread, begin=PD, end=PE + 3); u.hook_add(UC_HOOK_MEM_WRITE, mwrite, begin=PD, end=PD + 3)
    snaps = []
    for t in range(ticks):
        u.reg_write(UC_ARM_REG_SP, 0x80380000); u.reg_write(UC_ARM_REG_LR, RET); u.emu_start(0x80012764, RET, count=200000)
        b = bytes(u.mem_read(K, 8)); snaps.append(b.hex() + struct.pack('<III', struct.unpack('<I', u.mem_read(K + 0xC, 4))[0], struct.unpack('<I', u.mem_read(K + 8, 4))[0], struct.unpack('<I', u.mem_read(K + 0xC - 0xC + 0xC - 0x2D8 + 0x2CC - 0xC + 0xC, 4))[0] if False else 0).hex()
                     + bytes([u.mem_read(S + 0x140, 1)[0], u.mem_read(S + 0xEB, 1)[0]]).hex())
    return snaps, log
out = []
for v in range(400):
    ticks = rnd.choice([1, 3, 8, 20, 60])
    init = (rnd.choice([0, 0, 1, 2, 3]), rnd.choice([0, 2, 5, 6, 8, 9, 0x10, 0x11, 0x14]), rnd.choice([0, 1, 2, 0x31, 0x32, 0x33, 0xFF]), rnd.randrange(2), rnd.choice([0, 8, 9, 10]), rnd.getrandbits(32), rnd.choice([1, 1, 2, 4]), rnd.choice([0, 0, 1]), rnd.randrange(2), rnd.randrange(2), rnd.randrange(2))
    p = rnd.choice([0.0, 0.05, 0.3, 0.7, 1.0]); q = rnd.choice([0.0, 0.5, 1.0])
    gen = lambda n, pr, bits: [(rnd.getrandbits(32) & ~bits) | (sum(b for b in bits_list if rnd.random() < pr)) for _ in range(n)]
    bits_list = [0x800, 0x1000]
    pdv = [(rnd.getrandbits(32) & ~0x1800) | (0x800 if rnd.random() < p else 0) | (0x1000 if rnd.random() < p else 0) for _ in range(ticks * 30)]
    pev = [(rnd.getrandbits(32) & ~0x800) | (0x800 if rnd.random() < q else 0) for _ in range(ticks * 4)]
    snaps, log = one(ticks, init, pdv, pev)
    out.append('KEY %d %s | %s | %s | %s | %s | %s | %d %d %d' % (ticks, ' '.join(map(str, init)), ' '.join('%x' % x for x in pdv[:log['pdi']]), ' '.join('%x' % x for x in pev[:log['pei']]), ' '.join(snaps), ' '.join('%x' % x for x in log['w']) or '-', ' '.join(map(str, log['beep'])) or '-', log['delay'], log['pdi'], log['pei']))
open(sys.argv[2], 'w').write('\n'.join(out) + '\n'); print(len(out), 'vectors')
