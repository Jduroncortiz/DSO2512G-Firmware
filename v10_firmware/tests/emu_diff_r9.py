#!/usr/bin/env python3
"""Differential vector generator for V10-R9: runs the STOCK V2.0.5-III routines (from YOUR compatible application body) in a Unicorn ARM model
with only the FPGA register accessors (0x80015468 write, 0x800153F4 read) intercepted, and records their behaviour on seeded random inputs.
tests/test_r9_host.c then checks the reconstruction against tests/vectors/r9_vectors.txt. No hardware, no synthetic instrument data: this is
a CPU model executing stock instructions. Usage: python3 emu_diff_r9.py STOCK_BODY.bin OUT_VECTORS.txt   (needs `pip install unicorn`)."""
import sys, struct, random, hashlib
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_ARM, UC_HOOK_CODE
from unicorn.arm_const import *
BODY_SHA = '34ea72acf71454fb8a9170666cfd148e84dbccf53305fc79a118c25b59f6be9a'
body = open(sys.argv[1], 'rb').read()
assert hashlib.sha256(body).hexdigest() == BODY_SHA, 'unexpected stock body'
S, SH, WRAPW = 0x801B1FB8, 0x8009E338, 0x8009E300
RET = 0x80300000
class M:
    def __init__(s):
        s.u = Uc(UC_ARCH_ARM, UC_MODE_ARM); s.u.mem_map(0x80000000, 0x400000); s.u.mem_write(0x80000000, body)
        s.writes = []; s.rd = []
        s.u.hook_add(UC_HOOK_CODE, s.hook)
    def hook(s, uc, addr, size, ud):
        if addr == 0x80015468:
            s.writes.append((uc.reg_read(UC_ARM_REG_R0), uc.reg_read(UC_ARM_REG_R1))); uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))
        elif addr == 0x800153F4:
            uc.reg_write(UC_ARM_REG_R0, s.rd.pop(0) if s.rd else 0); uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))
    def run(s, entry, regs=(), stop=RET):
        u = s.u; u.reg_write(UC_ARM_REG_SP, 0x80380000); u.reg_write(UC_ARM_REG_LR, RET)
        for i, v in enumerate(regs): u.reg_write(UC_ARM_REG_R0 + i, v & 0xFFFFFFFF)
        u.emu_start(entry, stop, count=200000)
def f2b(f): return struct.unpack('<I', struct.pack('<f', f))[0]
rnd = random.Random(20261220)
out = []
def setcfg(m, c):
    m.u.mem_write(S + 0, bytes([c['mode']])); m.u.mem_write(S + 2, bytes([c['chb']]))
    m.u.mem_write(S + 0x10, struct.pack('<i', c['size'])); m.u.mem_write(S + 0x30, struct.pack('<i', c['tail'])); m.u.mem_write(S + 0x44, struct.pack('<i', c['head']))
    m.u.mem_write(S + 0xE0, struct.pack('<HH', c['w0'], c['w1'])); m.u.mem_write(S + 0xE4, struct.pack('<I', c['fb']))
    m.u.mem_write(S + 0xED, bytes([c['ed'], c['ee']])); m.u.mem_write(S + 0x157, bytes([c['f157']]))
    m.u.mem_write(WRAPW, struct.pack('<I', c['wrap']))
    m.u.mem_write(S + 0xD8, struct.pack('<II', c['wa'], c['wb']))
def rc():
    return dict(mode=rnd.choice([0, 0, 1, 2]), chb=rnd.choice([0, 1, 1, 2]), size=rnd.choice([0x1800, 4096, 3000, 65536]), tail=rnd.randrange(0, 7000),
                head=rnd.randrange(0, 7000), w0=rnd.randrange(0, 300), w1=0, fb=f2b(rnd.choice([1.0, 1.5, 2.0, 3.25, 7.0, 10.0, 99.5, 250.0, 1000.0, 4095.75, 0.5, 20000000.0])),
                ed=rnd.choice([0, 1]), ee=rnd.choice([0, 1]), f157=rnd.choice([0, 1]), wrap=rnd.randrange(1, 9000), wa=rnd.randrange(0, 600), wb=rnd.randrange(0, 600))
n = 0
for k in range(400):                                    # setup_capture 0x8000F6AC
    c = rc(); c['w1'] = (c['w0'] + rnd.randrange(0, 300)) & 0xFFFF
    if rnd.random() < 0.05: c['w1'] = (c['w0'] - 1) & 0xFFFF
    m = M(); setcfg(m, c); sh0 = rnd.randrange(256); m.u.mem_write(SH, bytes([sh0])); fl = rnd.choice([0, 1])
    m.run(0x8000F6AC, [fl])
    sh1 = m.u.mem_read(SH, 1)[0]
    out.append('SETUP %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %s' % (c['mode'], c['chb'], c['size'], c['tail'], c['head'], c['w0'], c['w1'], c['fb'], c['ed'], c['ee'], c['f157'], c['wrap'], sh0, fl, sh1, len(m.writes), 0,
                                                                          ' '.join('%d %d' % w for w in m.writes)))
for k in range(300):                                    # get_trigger_pos 0x8000F660
    c = rc(); m = M(); setcfg(m, c); v = rnd.choice([rnd.randrange(0, 5), rnd.randrange(0, 8000), rnd.randrange(0, 1 << 32)]); m.rd = [v]
    m.run(0x8000F660); r = m.u.reg_read(UC_ARM_REG_R0)
    out.append('TPOS %d %d %d %d %d %d' % (c['chb'], c['ed'], c['wrap'], v, r, len(m.writes)))
for k in range(300):                                    # set_trigger 0x8000FC58: s[0x42], s[0x40], s16 s[0x48]
    m = M(); en, b16, lv = rnd.choice([0, 1, 2]), rnd.choice([0, 1]), rnd.choice([rnd.randrange(-40, 300), rnd.randrange(-32768, 32768)])
    m.u.mem_write(S + 0x42, bytes([en])); m.u.mem_write(S + 0x40, bytes([b16])); m.u.mem_write(S + 0x48, struct.pack('<h', lv))
    m.run(0x8000FC58); out.append('TRIG %d %d %d %d %d' % (en, b16, lv, m.writes[0][0], m.writes[0][1]))
for k in range(200):                                    # meas_amplitude loop 0x80006AD8 (selector != 0 path), stop before post-loop
    m = M(); n_ = rnd.choice([0, 1, 2, 17, 300, 1000]); data = bytes(rnd.randrange(256) for _ in range(n_)); DA = 0x80280000
    m.u.mem_write(DA, data); s0 = rnd.choice([0, 1, 2]); s90 = rnd.choice([rnd.randrange(-100000, 100000), 1000, 100]); off = rnd.choice([0, rnd.randrange(-10**6, 10**6), rnd.randrange(-2**40, 2**40)])
    m.u.mem_write(S, bytes([s0])); m.u.mem_write(S + 0x90, struct.pack('<i', s90)); m.u.mem_write(S + 0xC0, struct.pack('<q', off)); m.u.mem_write(S + 0x98, struct.pack('<q', off))
    sp0 = 0x80380000; m.u.mem_write(sp0 + 0x4B0, struct.pack('<I', n_))
    m.run(0x80006AD4, [DA, 0x80290000, 1, 0], stop=0x80006BAC)
    sp = m.u.reg_read(UC_ARM_REG_SP); rd = lambda a: struct.unpack('<I', bytes(m.u.mem_read(a, 4)))[0]
    sm = rd(sp + 4); sq = m.u.reg_read(UC_ARM_REG_R8) | (rd(sp + 0x18) << 32); mx = m.u.reg_read(UC_ARM_REG_R0); mn = m.u.reg_read(UC_ARM_REG_R3)
    s32 = lambda v: v - (1 << 32) if v >> 31 else v
    out.append('MEAS %d %d %d %d %s %d %d %d %d' % (s0, s90, n_, off, data.hex() or '-', s32(sm), s32(mx), s32(mn), sq))
open(sys.argv[2], 'w').write('\n'.join(out) + '\n')
print(len(out), 'vectors')
