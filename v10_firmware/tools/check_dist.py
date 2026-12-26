#!/usr/bin/env python3
"""Build-separation guard (R19; launch-directory independent R21; R25-R1: no blanket exemptions). Fails if the tracked tree (git ls-files of the WHOLE repository) or a given
directory contains tier-3 material by NAME: stock-derived tables, LOCAL_ONLY material, or binary-type files. This is a filename/hash policy check ONLY: passing it does not prove
licensing, provenance or the absence of stock-derived content in files with innocuous names.
Usage: check_dist.py [DIR]      (default: git ls-files of the repository containing this script)
       check_dist.py --selftest (builds temporary trees; no repository access)
Paths are normalised before any rule is applied (backslashes -> '/', leading './' and duplicate separators removed, matching is case-insensitive).
There are NO directory-wide exemptions. The only exceptions are PINNED entries: a file is exempt only if its normalised path AND its SHA-256 both match exactly."""
import sys, subprocess, os, re, hashlib, tempfile
BAD = [r'stock_derived/generated/', r'(^|/)LOCAL_ONLY', r'\.(bin|elf|dis|hex|img|dump)$', r'(^|/)app_candidate', r'body\.bin', r'(^|/)app_image[^/]*\.bin$', r'SYNTHETIC_BUILD_NOT_FOR_RELEASE']
PINNED = {   # exact path -> SHA-256; justification beside each entry
    'manifests/r8_1/gen3_append.bin': 'ef810aaa0df8051290b44a92277433dd910f68de2d1306970ce63b30a939d21a',            # frozen R8.1 payload (7,296 B), compiled from this project's own source; approved provenance
    'v10_firmware/tests/vectors/cal_default_model.bin': 'b7ca5d44237bc0ff26d787cbb7d94a96c06dd3446069d51c4f2a44a4cbe08b64',   # 144 B R12 differential-test vector: the default front-end calibration model (36 identical words), not a table, not per-unit data
}
HERE = os.path.dirname(os.path.abspath(__file__))
def norm(p): return re.sub(r'/+', '/', p.replace('\\', '/')).lstrip('/') if p.startswith('/') else re.sub(r'/+', '/', re.sub(r'^(\./)+', '', p.replace('\\', '/')))
def repo_root():
    return subprocess.run(['git', '-c', 'safe.directory=*', '-C', HERE, 'rev-parse', '--show-toplevel'], capture_output=True, text=True, check=True).stdout.strip()
def files(d):
    if d: return [os.path.relpath(os.path.join(r, f), d) for r, _, fs in os.walk(d) for f in fs], d
    root = repo_root()
    out = subprocess.run(['git', '-c', 'safe.directory=*', '-C', root, 'ls-files', '-z'], capture_output=True, text=True, check=True).stdout
    return [f for f in out.split('\0') if f], root
def pinned_ok(base, n, raw):
    want = PINNED.get(n)
    if want is None: return False
    try: return hashlib.sha256(open(os.path.join(base, raw), 'rb').read()).hexdigest() == want
    except OSError: return False
def check(lst, base):
    bad = []
    for raw in lst:
        n = norm(raw)
        if not n: continue
        if any(re.search(p, n, re.I) for p in BAD) and not pinned_ok(base, n, raw): bad.append(n)
    return bad
def selftest():
    def mk(d, rel, data):
        p = os.path.join(d, *rel.split('/')); os.makedirs(os.path.dirname(p), exist_ok=True); open(p, 'wb').write(data)
    ok = True
    def expect(name, cond):
        nonlocal ok
        print(('PASS ' if cond else 'FAIL ') + name); ok = ok and cond
    with tempfile.TemporaryDirectory() as d:
        mk(d, 'arm_build/out/x.bin', b'1'); mk(d, 'v10_firmware/tests/vectors/other.bin', b'2'); mk(d, 'a/b/LOCAL_ONLY_x/c.txt', b'3'); mk(d, 'stock_derived/generated/t.c', b'4')
        mk(d, 'manifests/r8_1/gen3_append.bin', b'tampered'); mk(d, 'v10_firmware/tests/vectors/cal_default_model.bin', b'tampered'); mk(d, 'ok/readme.md', b'ok'); mk(d, 'copy/manifests/r8_1/gen3_append.bin', b'x')
        lst, base = files(d); bad = set(check(lst, d))
        for n in ('arm_build/out/x.bin', 'v10_firmware/tests/vectors/other.bin', 'a/b/LOCAL_ONLY_x/c.txt', 'stock_derived/generated/t.c', 'manifests/r8_1/gen3_append.bin', 'v10_firmware/tests/vectors/cal_default_model.bin', 'copy/manifests/r8_1/gen3_append.bin'):
            expect('refused: ' + n, n in bad)
        expect('allowed: ok/readme.md', 'ok/readme.md' not in bad)
        expect('synthetic-build marker refused', check(['x/out/SYNTHETIC_BUILD_NOT_FOR_RELEASE.txt'], d) == ['x/out/SYNTHETIC_BUILD_NOT_FOR_RELEASE.txt'])
        expect('windows separators refused', check(['arm_build\\out\\y.bin', '.\\vectors\\z.BIN'], d) == ['arm_build/out/y.bin', 'vectors/z.BIN'])
        expect('upper-case extension refused', check(['x/Y.ELF'], d) == ['x/Y.ELF'])
    with tempfile.TemporaryDirectory() as d:    # genuine pinned content is accepted only at the exact path
        root = repo_root()
        for rel in PINNED:
            src = os.path.join(root, rel)
            if os.path.exists(src): mk(d, rel, open(src, 'rb').read()); mk(d, 'other/' + rel, open(src, 'rb').read())
        bad = check([os.path.relpath(os.path.join(r, f), d) for r, _, fs in os.walk(d) for f in fs], d)
        expect('pinned exact path+hash accepted', all(rel not in bad for rel in PINNED if os.path.exists(os.path.join(root, rel))))
        expect('pinned content at another path refused', all('other/' + rel in bad for rel in PINNED if os.path.exists(os.path.join(root, rel))))
    print('selftest ' + ('OK' if ok else 'FAILED')); return 0 if ok else 1
if __name__ == '__main__':
    if len(sys.argv) > 1 and sys.argv[1] == '--selftest': sys.exit(selftest())
    lst, base = files(sys.argv[1] if len(sys.argv) > 1 else None)
    bad = check(lst, base)
    print('\n'.join('FORBIDDEN: ' + b for b in bad) if bad else 'dist check OK: no stock-derived tables or binaries in the tree (name/hash policy only)'); sys.exit(1 if bad else 0)
