#!/usr/bin/env python3
"""V10-R12: the STOCK capture/trigger state machine 0x8001B314 (with signal-present update 0x8001BFE4, timers 0x80003E0C/0x80001960 and the real apply_config 0x8000F900)
executed in a Unicorn ARM model from the stock body. Only the FPGA register read 0x800153F4 (scripted values), the register write 0x80015468 (recorded) and the
free-running counter 0x8001D95C (scripted) are replaced. No instrument data: scenarios are random control-byte combinations on settings images derived by the stock refresh chain.
Usage: emu_diff_r12_trig.py STOCK_BODY R11_VECTORS OUT"""
import sys, struct, random, hashlib
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_ARM, UC_HOOK_CODE
from unicorn.arm_const import *
body = open(sys.argv[1], 'rb').read(); assert hashlib.sha256(body).hexdigest() == '34ea72acf71454fb8a9170666cfd148e84dbccf53305fc79a118c25b59f6be9a'
S, RB, RET, SH = 0x801B1FB8, 0x8009E2F8, 0x80300000, 0x8009E330
rnd = random.Random(20261224)
bases = []
for l in open(sys.argv[2]):
    t = l.split()
    if t[0] == 'CHAIN' and t[2] == '0':
        img = bytearray(bytes.fromhex(t[3]))
        if img[1] in (1, 4, 5) and int.from_bytes(img[0xD0:0xD8], 'little') != 0 and img[0xEF] != 2 and img[0xED] == 0 and 0 < int.from_bytes(img[0xD8:0xDC], 'little') < 70000: bases.append((bytes(img), tuple(map(int, t[4:8]))))
print(len(bases), 'bases')
out = []
for k in range(300):
    img, (w8, w12, w16, w20) = rnd.choice(bases); img = bytearray(img)
    img[0] = rnd.choice([0, 1, 1, 1, 2]); img[0xE8] = rnd.choice([0, 1]); img[0xE9] = rnd.choice([0, 1]); img[0xEA] = rnd.choice([0, 1]); img[0xEC] = rnd.choice([0, 0, 1, 2])
    img[0x41] = rnd.choice([0, 1]); img[0x43] = rnd.choice([0, 1]); img[0x40] = rnd.choice([0, 1]); img[0x157] = rnd.choice([0, 1]); img[0x48:0x4A] = struct.pack('<h', rnd.randrange(29, 228))
    roll = rnd.random() < .4
    if roll: img[0xED] = 1; img[0xEE] = rnd.choice([0, 0, 1]); img[0xEC] = rnd.choice([0, 3, 3]); img[0x157] = 0
    prev = rnd.choice([0, rnd.randrange(0, 40), rnd.randrange(0, 70000)]); reg2 = rnd.randrange(256); tog = rnd.choice([0, 1]); sig = rnd.choice([0, 1])
    u = Uc(UC_ARCH_ARM, UC_MODE_ARM); u.mem_map(0x80000000, 0x400000); u.mem_write(0x80000000, body); u.mem_map(0x01C00000, 0x400000)
    u.mem_write(S, bytes(img)); u.mem_write(RB + 4, struct.pack('<IIIII', 250000000, w8, w12, w16, w20)); u.mem_write(SH, bytes([sig, tog])); u.mem_write(SH + 4, struct.pack('<I', prev)); u.mem_write(0x8009E338, bytes([reg2]))
    st = {'now': 0, 'reads': [], 'writes': []}
    def hook(uc, a, sz, ud):
        if a == 0x8001D95C: uc.reg_write(UC_ARM_REG_R0, st['now'] & 0xFFFFFFFF); uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))
        elif a == 0x800153F4:
            reg = uc.reg_read(UC_ARM_REG_R0)
            v = (rnd.randrange(4) if reg == 0x0F and rnd.random() < .5 else (1 if rnd.random() < .4 else 0) | rnd.randrange(2) << 1) if reg == 0x0F else (rnd.randrange(65536) if reg in (0x12, 9) else 0)
            st['reads'].append((reg, v)); uc.reg_write(UC_ARM_REG_R0, v); uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))
        elif a == 0x80015468: st['writes'].append((uc.reg_read(UC_ARM_REG_R0), uc.reg_read(UC_ARM_REG_R1))); uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))
    u.hook_add(UC_HOOK_CODE, hook)
    nt = 14; lines = []; now = rnd.randrange(2**32); ok = True
    for tk in range(nt):
        now = (now - 3 * rnd.choice([0, 10, 100, 1000, 5000, 50000, 300000, 700000, 2000000, 100, 1000])) & 0xFFFFFFFF; st['now'] = now; st['reads'] = []; st['writes'] = []
        u.reg_write(UC_ARM_REG_SP, 0x80380000); u.reg_write(UC_ARM_REG_LR, RET)
        try: u.emu_start(0x8001B314, RET, count=2000000)
        except Exception: ok = False; break
        post = bytes(u.mem_read(S, 0x159)); fl = bytes(u.mem_read(SH, 2)); r2 = bytes(u.mem_read(0x8009E338, 1))
        lines.append('TICK %d %d %s %d %s %s %s' % (now, len(st['reads']), ' '.join('%d:%d' % x for x in st['reads']) or '-', len(st['writes']), ' '.join('%d:%d' % x for x in st['writes']) or '-', post.hex(), '%d %d %d' % (fl[0], fl[1], r2[0])))
    if ok: out.append('SCEN %s %d %d %d %d %d %d %d %d %d' % (bytes(img).hex(), 250000000, w8, w12, w16, w20, reg2, tog * 2 + sig, prev, len(lines))); out += lines
open(sys.argv[3], 'w').write('\n'.join(out) + '\n'); print(sum(l.startswith('SCEN') for l in out), 'scenarios')
