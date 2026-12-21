#!/usr/bin/env python3
"""R23: Unicorn runs of the stock fast-timebase driver 0x8001331C (unmodified: trigger probe 0x8001058C, ring geometry 0x80010720, resampler 0x800064E0, alignment 0x80010964)
and of the resampler alone. Only the FPGA transfer 0x8000F7DC is replaced by a stub that fills the destination from a deterministic NUMERICAL test pattern (a triangle wave plus
hash noise, defined below and replicated in tests/test_r23_interp_host.c). That pattern is a controlled input for algorithm equivalence; it is NOT an instrument or acquisition model.
Usage: emu_diff_r23_interp.py STOCK_BODY OUT"""
import sys, struct, random
from unicorn import *
from unicorn.arm_const import *
body = open(sys.argv[1], 'rb').read(); S = 0x801B1FB8; ST = 0x8009E340; CLK = 0x8009E2FC
LADDER = [200000, 125000, 100000, 50000, 40000, 25000, 20000, 12500]
M = 0xFFFFFFFF
def pat(seed, ch, idx, inc, ph, amp):
    x = (idx * inc + ph) & 0xFFFF; t = x if x < 32768 else 65535 - x
    h = ((((seed * 2654435761) & M) + ch * 40503 + ((idx * 2246822519) & M)) & M) >> 13 & 0xFFFF
    v = 128 + (((t - 16384) * amp) >> 15) + (h % 7 - 3)
    return max(0, min(255, v))
def mk():
    u = Uc(UC_ARCH_ARM, UC_MODE_ARM); u.mem_map(0x80000000, 0x400000); u.mem_write(0x80000000, body); u.mem_map(0x80400000, 0x200000); return u
def call(u, pc, regs, stack=()):
    for i, v in enumerate(regs): u.reg_write(UC_ARM_REG_R0 + i, v & M)
    sp = 0x80380000
    for i, v in enumerate(stack): u.mem_write(sp + 4 * i, struct.pack('<I', v & M))
    u.reg_write(UC_ARM_REG_SP, sp); u.reg_write(UC_ARM_REG_LR, 0x80300000); u.emu_start(pc, 0x80300000, count=20000000)
def setw(u, a, v, n=4): u.mem_write(a, int(v & ((1 << (8 * n)) - 1)).to_bytes(n, 'little'))
o = open(sys.argv[2], 'w'); rnd = random.Random(23)
def resample_case(i):
    u = mk(); ns = rnd.choice(LADDER + [rnd.randrange(5000, 400000)]); n = min(300, rnd.choice([rnd.randrange(1, 300), 5 * (1000000 // ns) if ns else 1, 300]))
    s0 = rnd.randrange(0, 2); s2 = rnd.randrange(0, 2); clk = rnd.choice([250000000, 250000000, 200000000, 100000000, rnd.randrange(1000, 400000000)])
    rate = rnd.choice([0, clk, clk // 2, clk // 2 - 1, clk - 1, clk + 1, rnd.randrange(-10**6, 10**9)])
    data = bytes(pat(i, 0, k, rnd.randrange(1, 4000), rnd.randrange(65536), rnd.randrange(0, 256)) for k in range(400)); res = []
    for sent in (0xAA, 0x55):
        u = mk(); u.mem_write(S, bytes(0x160)); setw(u, S, s0, 1); setw(u, S + 2, s2, 1); setw(u, S + 0xD0, rate, 8); setw(u, S + 0xF0, ns); setw(u, CLK, clk)
        u.mem_write(0x801EA4D0, data); u.mem_write(0x801EDB80, bytes([sent]) * 700)
        call(u, 0x800064E0, [0x801EA4D0, 0x801EDB80, n, ns]); res.append(bytes(u.mem_read(0x801EDB80, 700)))
    nout = sum(1 for k in range(700) if res[0][k] == res[1][k]); assert all(res[0][k] == res[1][k] for k in range(nout))
    o.write('R %d %d %d %d %d %d %d %s %s\n' % (ns, n, s0, s2, clk, rate, nout, data.hex(), res[0][:nout].hex()))
def full_case(i):
    ns = rnd.choice(LADDER); u_ = 1000000 // ns; size = rnd.randrange(3000, 20000); head = rnd.randrange(size)
    cfg = dict(ns=ns, chb=rnd.randrange(2), trig_b=rnd.randrange(2), slope=rnd.randrange(2), level=rnd.randrange(-20, 300), lstop=rnd.randrange(-20, 300), s0=rnd.choice([1, 1, 0, 2]), head=head, size=size,
               s38=rnd.choice([0, rnd.randrange(-5000, 5000), rnd.randrange(1, 60000), -rnd.randrange(1, 60000)]), tb64=rnd.choice([10, 20, 50, 100, 1000]),
               clk=rnd.choice([250000000, 250000000, 100000000]), rate=rnd.choice([250000000, 125000000, 40000000, 0]), frame=rnd.randrange(10),
               seed=i, inc=rnd.choice([rnd.randrange(30, 600), rnd.randrange(30, 6000)]), ph=rnd.randrange(65536), amp=rnd.choice([rnd.randrange(60, 256), 200]))
    u = mk(); u.mem_write(S, bytes(0x160)); setw(u, S, cfg['s0'], 1); setw(u, S + 0x136, cfg['lstop'], 2); setw(u, S + 2, cfg['chb'], 1); setw(u, S + 0x10, size); setw(u, S + 0x18, cfg['tb64'], 8); setw(u, S + 0x38, cfg['s38'], 8)
    setw(u, S + 0x40, cfg['trig_b'], 1); setw(u, S + 0x42, cfg['slope'], 1); setw(u, S + 0x44, head); setw(u, S + 0x48, cfg['level'], 2); setw(u, S + 0xD0, cfg['rate'], 8)
    setw(u, S + 0xEF, 1, 1); setw(u, S + 0xF0, ns); setw(u, CLK, cfg['clk']); setw(u, ST + 0xC, cfg['frame']); log = []
    def fetch(uc, a, sz, ud):
        dst, start, count, chan = [uc.reg_read(r) for r in (UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3)]
        par = struct.unpack('<I', bytes(uc.mem_read(uc.reg_read(UC_ARM_REG_SP), 4)))[0]
        assert par == 1; log.append((start, count, chan))
        uc.mem_write(dst, bytes(pat(cfg['seed'], chan, (start + k) % size, cfg['inc'], cfg['ph'], cfg['amp']) for k in range(count)))
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))
    u.hook_add(UC_HOOK_CODE, fetch, begin=0x8000F7DC, end=0x8000F7DC)
    call(u, 0x8001331C, [])
    A = bytes(u.mem_read(0x801EDB80, 680)); B = bytes(u.mem_read(0x801EF6D8, 680)); st = struct.unpack('<4I', bytes(u.mem_read(ST, 16)))
    o.write('F %s %s %s %s %s\n' % (' '.join(str(cfg[k]) for k in ('ns', 'chb', 'trig_b', 'slope', 'level', 'lstop', 's0', 'head', 'size', 's38', 'tb64', 'clk', 'rate', 'frame', 'seed', 'inc', 'ph', 'amp')),
            ' '.join(map(str, st)), ';'.join('%d,%d,%d' % t for t in log), A.hex(), B.hex()))
for i in range(300): resample_case(i)
for i in range(1200): full_case(i)
