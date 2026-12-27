#!/usr/bin/env python3
"""R20 static stack bound (OFFLINE ESTIMATE, not a measurement). Frame sizes come from gcc -fstack-usage (.su files), calls from the disassembly (direct bl/b to a symbol).
Indirect calls (blx rN / bx rN other than lr) are bounded by the largest static chain among address-taken functions (function addresses found as 32-bit words in the image) - conservative.
Assumptions marked in the output: libgcc/assembly helpers 64 B each (U), exception entry adds the 4 mode stacks separately, no recursion expected (cycles are reported).
Usage: stack_report.py ELF OUTDIR_WITH_SU [--limit BYTES]"""
import sys, re, subprocess, os, glob, struct
elf, sudir = sys.argv[1], sys.argv[2]; limit = int(sys.argv[sys.argv.index('--limit') + 1]) if '--limit' in sys.argv else None
tc = os.environ.get('CROSS', 'arm-none-eabi-')
nm = subprocess.run([tc + 'nm', '-S', '--defined-only', elf], capture_output=True, text=True, check=True).stdout
funcs = {}
for l in nm.splitlines():
    p = l.split()
    if len(p) == 4 and p[2] in 'tTwW': funcs[p[3]] = (int(p[0], 16), int(p[1], 16))
frame = {}
for f in glob.glob(os.path.join(sudir, '**', '*.su'), recursive=True):
    for l in open(f):
        m = re.match(r'.*?:\d+:\d+:(\S+)\t(\d+)\t', l)
        if m: frame[m.group(1)] = int(m.group(2))
def fr(n):
    if n in frame: return frame[n]
    b = re.sub(r'\.(part|isra|constprop|cold)\.\d+', '', n)
    return frame.get(b, 64)             # helper / assembly: 64 B assumed (U)
dis = subprocess.run([tc + 'objdump', '-m', 'arm926ej-s', '-d', elf], capture_output=True, text=True, check=True).stdout
calls, indirect, cur = {}, set(), None
for l in dis.splitlines():
    m = re.match(r'[0-9a-f]+ <(\S+)>:', l)
    if m: cur = m.group(1); calls.setdefault(cur, set()); continue
    if cur is None: continue
    m = re.search(r'\t(\w+)\s+(?:[0-9a-f]+ <([^>+]+)(?:\+0x[0-9a-f]+)?>|(\w+))\s*$', l.split(';')[0].rstrip())
    if not m: continue
    mm = re.match(r'(blx|bx|bl|b)(?:eq|ne|cs|hs|cc|lo|mi|pl|vs|vc|hi|ls|ge|lt|gt|le)?$', m.group(1))
    if not mm: continue
    op, tgt, reg = mm.group(1), m.group(2), m.group(3)
    if tgt and tgt != cur and op in ('bl', 'b'): calls[cur].add(tgt)
    elif reg and (op == 'blx' or (op == 'bx' and reg != 'lr')): indirect.add(cur)
img = open(elf, 'rb').read()
by_addr = {a: n for n, (a, _) in funcs.items()}
taken = set()
for off in range(0, len(img) - 3, 4):
    w = struct.unpack_from('<I', img, off)[0]
    if w in by_addr: taken.add(by_addr[w])
memo, onstack, cycles = {}, set(), set(); nxt = {}
def depth(n):
    if n in memo: return memo[n]
    if n in onstack: cycles.add(n); return 0
    onstack.add(n); best = 0
    bc = None
    for c in calls.get(n, ()):
        d = depth(c)
        if d > best or bc is None: best, bc = d, c
    nxt[n] = bc
    onstack.discard(n); memo[n] = fr(n) + best; return memo[n]
ind = max([depth(n) for n in taken] or [0]); indroot = max(taken, key=depth) if taken else None
def path(n):
    o = []
    while n and n not in o: o.append('%s=%d' % (n, fr(n))); n = nxt.get(n)
    return ' > '.join(o)
def total(n):
    d = depth(n)
    # add the indirect bound once if the chain contains an indirect call site (conservative: any reachable one)
    seen, st, has = set(), [n], False
    while st:
        x = st.pop()
        if x in seen: continue
        seen.add(x); has |= x in indirect; st.extend(calls.get(x, ()))
    return d + (ind if has else 0), has
roots = ['main', 'plat_exception', 'app_usb_service', 'app_step', 'app_view_draw', 'power_tick']
print('STATIC STACK ESTIMATE (not measured; helpers 64 B assumed; frames from -fstack-usage)')
worst = 0
for r in roots:
    if r in funcs:
        t, h = total(r); print('%-18s %6d B%s' % (r, t, '  (+indirect bound %d)' % ind if h else '')); worst = max(worst, t if r == 'main' else 0)
big = sorted(((fr(n), n) for n in funcs), reverse=True)[:8]
print('PATH main: ' + path('main')); print('PATH worst indirect target: ' + path(indroot))
print('largest frames:', ', '.join('%s=%d' % (n, b) for b, n in big))
if cycles: print('CYCLES (possible recursion): ' + ' '.join(sorted(cycles)))
print('address-taken functions considered for indirect calls:', len(taken))
if limit is not None:
    ok = worst <= limit; print('main bound %d B vs SVC stack %d B -> %s' % (worst, limit, 'OK' if ok else 'EXCEEDS')); sys.exit(0 if ok else 1)
