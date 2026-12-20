#!/usr/bin/env python3
"""Runs the ARM-linked 64-bit division veneers and acq_plan_make from out/v10_app.elf in a Unicorn ARM model (no hardware). usage: emu_veneer_r9.py out/v10_app.elf out/v10_app.bin NM_TOOL"""
import sys, subprocess, random, struct
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_ARM
from unicorn.arm_const import *
elf, binf, nm = sys.argv[1:4]
sym = {l.split()[2]: int(l.split()[0], 16) for l in subprocess.check_output([nm, elf], text=True).splitlines() if len(l.split()) == 3}
u = Uc(UC_ARCH_ARM, UC_MODE_ARM); u.mem_map(0x80000000, 0x40000); u.mem_write(0x80000000, open(binf, 'rb').read())
M = (1 << 64) - 1
def call(fn, regs, stack=()):
    sp = 0x8003F000
    for i, v in enumerate(stack): u.mem_write(sp + 4 * i, struct.pack('<I', v & 0xFFFFFFFF))
    u.reg_write(UC_ARM_REG_SP, sp); u.reg_write(UC_ARM_REG_LR, 0x80030000)
    for i, v in enumerate(regs): u.reg_write(UC_ARM_REG_R0 + i, v & 0xFFFFFFFF)
    u.emu_start(sym[fn], 0x80030000, count=2000000)
    return [u.reg_read(UC_ARM_REG_R0 + i) for i in range(4)]
rnd = random.Random(1); bad = 0
for i in range(300):
    a = rnd.getrandbits(64); b = rnd.getrandbits(rnd.choice([8, 20, 40, 64])) or 1
    r = call('__aeabi_uldivmod', [a, a >> 64 if False else a >> 32, b, b >> 32]); q = r[0] | r[1] << 32; rm = r[2] | r[3] << 32
    bad += (q, rm) != (a // b, a % b)
    sa = a - (1 << 64) if a >> 63 else a; sb = b - (1 << 64) if b >> 63 else b
    r = call('__aeabi_ldivmod', [sa, (sa & M) >> 32, sb, (sb & M) >> 32]); q = (r[0] | r[1] << 32); rm = (r[2] | r[3] << 32)
    eq = abs(sa) // abs(sb) * (1 if (sa < 0) == (sb < 0) else -1); er = sa - eq * sb
    bad += (q, rm) != (eq & M, er & M)
# acq_plan_make(n, x, d0, out*): r0=n r1=x r2:r3=d0 (even pair), stack[0]=out ptr
for n, x, d0 in [(300, 600, 123456789012), (500, 4500, -987654321), (1, 3001, 5), (65536, 90000, 2**40)]:
    out = 0x80038000; u.mem_write(out, bytes(32))
    r = call('acq_plan_make', [n, x, d0 & 0xFFFFFFFF, (d0 & M) >> 32], [out])
    param, count, per, scaled = struct.unpack('<IIIxxxxq', bytes(u.mem_read(out, 24)))[0:4] if False else (None,) * 4
    pr = struct.unpack('<IIIIqI', bytes(u.mem_read(out, 32))) if False else None
    raw = bytes(u.mem_read(out, 32)); param, count, per = struct.unpack_from('<III', raw, 0); scaled = struct.unpack_from('<q', raw, 16)[0]
    ep = x // 3000 + (x % 3000 != 0); ec = x // ep; es = d0 if ec <= 1024 else int(((int(d0 / ep)) << 10 & M) if True else 0)
    if ec > 1024:
        t = int(abs(d0) // ep) * (1 if d0 >= 0 else -1); t = (t << 10) & M; t = t - (1 << 64) if t >> 63 else t
        es = int(abs(t) // ec) * (1 if t >= 0 else -1)
    bad += (r[0], param, count, per, scaled) != (0, ep, ec, ec * 25000 // n, es)
print('veneer/plan emulation mismatches:', bad); sys.exit(bad != 0)
