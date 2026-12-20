#!/usr/bin/env python3
"""V10-R15 differential vectors for the stock voltage-statistics engine 0x80006AD4 (incl. soft-float helpers, executed unmodified in the Unicorn ARM model).
Inputs are random sample buffers / settings (no instrument is simulated). Usage: emu_diff_r15_meas.py STOCK_BODY OUT"""
import sys, random, hashlib, struct
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_ARM
from unicorn.arm_const import *
body = open(sys.argv[1], 'rb').read()
assert hashlib.sha256(body).hexdigest() == '34ea72acf71454fb8a9170666cfd148e84dbccf53305fc79a118c25b59f6be9a'
S, BUF = 0x801B1FB8, 0x801EDB80
OUT = 0x801F1230; G = 0x8009E350; RET = 0x80300000; SP0 = 0x80380000
rnd = random.Random(20261228)
VT = [500, 1000, 2000, 5000, 10000, 20000, 50000, 100000, 200000, 500000, 1000000, 2000000, 5000000, 10000000]
def run(chan, buf, smax, smin, s0, vdiv, pos_run, pos_stop, gain, outinit, entry=0x80006AD4, ginit=None, extra=None):
    u = Uc(UC_ARCH_ARM, UC_MODE_ARM); u.mem_map(0x80000000, 0x400000); u.mem_write(0x80000000, body); u.mem_map(0x80400000, 0x200000)
    img = bytearray(0x158); img[0] = s0
    base = 0x90 if chan else 0x4C; pr = 0x98 if chan else 0x58; ps = 0xC0 if chan else 0x80; gg = 0xBC if chan else 0x7C
    img[base:base + 4] = struct.pack('<i', vdiv); img[pr:pr + 8] = struct.pack('<q', pos_run); img[ps:ps + 8] = struct.pack('<q', pos_stop); img[gg:gg + 2] = struct.pack('<H', gain)
    if extra:
        for off, val in extra.items(): img[off:off + len(val)] = val
    u.mem_write(S, bytes(img)); u.mem_write(BUF, bytes(buf)); u.mem_write(OUT, bytes(outinit)); u.mem_write(G, bytes(ginit) if ginit else bytes(32))
    u.mem_write(SP0 + 0x4B0, struct.pack('<I', len(buf)))
    u.reg_write(UC_ARM_REG_R0, BUF); u.reg_write(UC_ARM_REG_R1, OUT); u.reg_write(UC_ARM_REG_R2, chan); u.reg_write(UC_ARM_REG_R3, smax | smin << 8)
    u.reg_write(UC_ARM_REG_SP, SP0); u.reg_write(UC_ARM_REG_LR, RET); u.emu_start(entry, RET, count=20000000)
    return bytes(u.mem_read(OUT, 0x68)), bytes(u.mem_read(G, 32))
import math
def mkbuf(n):
    kind = rnd.choice(['rand', 'sine', 'dc', 'tiny', 'clip', 'square', 'noisy', 'square', 'sine'])
    if kind == 'rand': return [rnd.randrange(256) for _ in range(n)]
    if kind == 'dc': c = rnd.randrange(256); return [c] * n
    if kind == 'tiny': c = rnd.randrange(100, 160); return [c + rnd.randrange(-1, 2) for _ in range(n)]
    if kind == 'clip': return [rnd.choice([0, 3, 255, 252, rnd.randrange(256)]) for _ in range(n)]
    if kind == 'square': a, b = rnd.randrange(20, 120), rnd.randrange(130, 235); p = rnd.randrange(2, 60); ph = rnd.randrange(p); return [a if ((i + ph) // p) % 2 else b for i in range(n)]
    if kind == 'noisy': c = rnd.randrange(60, 200); w = rnd.randrange(2, 60); return [max(0, min(255, c + rnd.randrange(-w, w + 1))) for _ in range(n)]
    a = rnd.randrange(5, 120); c = rnd.randrange(100, 156); f = rnd.uniform(0.01, 0.5); return [max(0, min(255, int(c + a * math.sin(i * f)))) for i in range(n)]
out = []
for v in range(900):
    chan = rnd.choice([0, 1]); vdiv = rnd.choice(VT + [rnd.randrange(500, 10000000)])
    n = rnd.choice([300, 300, rnd.randrange(1, 3001), rnd.randrange(1, 40), 3000, 0])
    buf = mkbuf(n)
    if rnd.random() < 0.6 and n: smax, smin = max(buf), min(buf)
    else: smax, smin = rnd.randrange(256), rnd.randrange(256)
    s0 = rnd.choice([0, 1, 2]); gain = rnd.choice([1000, 1000, 1000, 900, 1100, 1013, rnd.randrange(0, 65536)])
    pos = lambda: rnd.choice([0, 0, rnd.randrange(-vdiv * 4, vdiv * 4), rnd.randrange(-vdiv * 8, vdiv * 8), 1, -1])
    pr, ps = pos(), pos()
    init = bytes(rnd.getrandbits(8) for _ in range(0x68))
    o, g = run(chan, buf, smax, smin, s0, vdiv, pr, ps, gain, init)
    out.append('ME %d %d %d %d %d %d %d %d %d %s %s %s %s' % (chan, smax, smin, s0, vdiv, pr, ps, gain, n, bytes(buf).hex() or '-', o.hex(), g.hex(), init.hex()))
# top/base 0x800061AC and frequency/duty 0x800066C8: G holds the raw max/min left by the previous 0x80006AD4 call (halfwords at +6/+8 A, +0xA/+0xC B)
for v in range(1200):
    eng = rnd.choice(['TB', 'FQ']); chan = rnd.choice([0, 1]); vdiv = rnd.choice(VT); n = rnd.choice([300, 300, rnd.randrange(1, 3001), rnd.randrange(1, 60), 3000])
    buf = mkbuf(n); smax, smin = (max(buf), min(buf)) if rnd.random() < 0.8 else (rnd.randrange(256), rnd.randrange(256))
    s0 = rnd.choice([0, 1, 2]); gain = rnd.choice([1000, 1000, 900, 1100, rnd.randrange(0, 65536)])
    pos = lambda: rnd.choice([0, 0, rnd.randrange(-vdiv * 4, vdiv * 4), rnd.randrange(-vdiv * 8, vdiv * 8)])
    pr, ps = pos(), pos()
    rmax, rmin = (max(buf) - 128, min(buf) - 128) if rnd.random() < 0.85 else (rnd.randrange(-128, 128), rnd.randrange(-128, 128))
    g = bytearray(32); struct.pack_into('<hhhh', g, 6, *((rmax, rmin, 0, 0) if chan == 0 else (0, 0, rmax, rmin))); struct.pack_into('<I', g, 0x14, rnd.choice([25000, rnd.randrange(1, 3000) * 1000, rnd.randrange(1, 10 ** 7), 1]))
    s1 = rnd.choice([1, 1, 4, 5]); tbi = rnd.randrange(0, 36); tb = [1, 2, 5][tbi % 3] * 10 ** (tbi // 3)
    extra = {1: bytes([s1]), 0x14: bytes([tbi]), 0x18: struct.pack('<Q', tb)}
    init = bytes(rnd.getrandbits(8) for _ in range(0x68))
    o, g2 = run(chan, buf, smax, smin, s0, vdiv, pr, ps, gain, init, entry=0x800061AC if eng == 'TB' else 0x800066C8, ginit=bytes(g), extra=extra)
    out.append('%s %d %d %d %d %d %d %d %d %d %d %d %s %s %s %s %s' % (eng, chan, smax, smin, s0, vdiv, pr, ps, gain, n, s1, tbi, bytes(buf).hex(), bytes(g).hex(), o.hex(), g2.hex(), init.hex()))
open(sys.argv[2], 'w').write('\n'.join(out) + '\n'); print(len(out), 'vectors')
