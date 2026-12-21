#!/usr/bin/env python3
"""R21: runs the ORIGINAL stock worker 0x8001747C (Unicorn) for roll settings and records its fetch parameters and the plan words it stores at 0x8009E360..0x8009E36C.
Controlled stub returns exist ONLY to observe the stock routine (the FPGA read 0x8000F7DC and the three measurement engines are stubbed and logged); this is reverse-engineering
evidence, not an acquisition model. Needs the local stock body: $STOCK_BODY. Output: tests/vectors/r21_roll.txt"""
import os, random, struct, sys
from unicorn import *
from unicorn.arm_const import *
body = open(os.environ.get('STOCK_BODY', os.path.expanduser('~/pkgwork/stock/body.bin')), 'rb').read()
S = 0x801B1FB8; SB = 0x8009E350
def f2b(x): return struct.unpack('<I', struct.pack('<f', x))[0]
def run(st):
    u = Uc(UC_ARCH_ARM, UC_MODE_ARM); u.mem_map(0x80000000, 0x400000); u.mem_write(0x80000000, body)
    img = bytearray(0x400)
    for k, (sz, v) in st.items(): img[k:k + sz] = int(v).to_bytes(sz, 'little')
    u.mem_write(S, bytes(img)); u.mem_write(0x801EDB80, bytes([128]) * 3000)
    stubs = {0x8000F7DC: 'F', 0x80006AD4: 'V', 0x800066C8: 'Q', 0x800061AC: 'T'}; calls = []; ret = 0x80300000
    def code(uc, a, sz, ud):
        if a in stubs:
            r = [uc.reg_read(x) for x in (UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3)]
            if stubs[a] == 'F':
                sp = uc.reg_read(UC_ARM_REG_SP); p = struct.unpack('<I', bytes(uc.mem_read(sp, 4)))[0]
                calls.append('F%x.%x.%x.%x' % (r[0], r[1], r[2], p) if False else 'F:%x:%d:%d:%d' % (r[0], r[1], r[2], r[3]) + ':%d' % p)
            else: calls.append('%s:%x' % (stubs[a], r[0]))
            uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))
    u.hook_add(UC_HOOK_CODE, code, begin=0x80000000, end=0x80100000)
    u.reg_write(UC_ARM_REG_SP, 0x80380000); u.reg_write(UC_ARM_REG_LR, ret)
    u.emu_start(0x8001747C, ret, count=3000000)
    sb = struct.unpack('<5I', bytes(u.mem_read(SB + 0x10, 20)))
    return calls, sb
def main():
    rnd = random.Random(21); out = []; n_ok = 0
    for i in range(400):
        e2 = rnd.choice([299, 299, 299, rnd.randrange(1, 300)]); e0 = rnd.choice([0, e2, rnd.randrange(0, e2 + 1)])
        fm = rnd.choice([1.0, 2.0, 10.0, 100.0, 1000.0, rnd.uniform(0.5, 4000.0), rnd.uniform(0.5, 60.0)]); fmb = f2b(fm)
        size = rnd.choice([0x8000, 0x10000, 0x100000, rnd.randrange(0x1000, 0x100000)]); tail = rnd.randrange(0, size); head = rnd.choice([rnd.randrange(0, size), rnd.randrange(0, tail + 1), tail, (tail + rnd.randrange(0, 5000)) % size])
        ee = rnd.randrange(2); s2 = rnd.randrange(2); s78 = rnd.choice([0, 0x1808, 1]); d0 = rnd.choice([rnd.randrange(1, 1 << 20), rnd.randrange(1, 1 << 40), 1000000, 0x1234]); md = rnd.choice([0, 1, 1])
        n = e2 - e0 + 1; x = int(n * fm)
        if x < 1: continue
        st = {0x00: (1, md), 0x02: (1, s2), 0x78: (4, s78), 0x10: (4, size), 0x30: (4, tail), 0x44: (4, head), 0xD0: (8, d0), 0xE0: (2, e0), 0xE2: (2, e2), 0xE4: (4, fmb), 0xED: (1, 1), 0xEE: (1, ee), 0xEF: (1, 0)}
        calls, sb = run(st)
        fetch = [c for c in calls if c[0] == 'F']
        assert fetch, (st, calls)
        out.append('ROLLF %x %x %x %x %x %x %x %x %x %x %x | %s | %x %x %x %x' % (md, s2, s78, size, tail & 0xFFFFFFFF, head, ee, e0, e2, fmb, d0, ' '.join(fetch), sb[0], sb[1], sb[2], sb[3]))
    os.makedirs('tests/vectors', exist_ok=True)
    open('tests/vectors/r21_roll.txt', 'w').write('\n'.join(out) + '\n'); print(len(out), 'vectors')
main()
