#!/usr/bin/env python3
"""Build-separation guard (R19; launch-directory independent R21; R25-R1: no blanket exemptions; Stage 5: vectors directory closed, content check, exit codes). Fails if the tracked tree (git ls-files of the WHOLE repository) or a given
directory contains tier-3 material by NAME: stock-derived tables, LOCAL_ONLY material, or binary-type files. This is a filename/hash policy check ONLY: passing it does not prove
licensing, provenance or the absence of stock-derived content in files with innocuous names.
Usage: check_dist.py [DIR]      (default: git ls-files of the repository containing this script)
       check_dist.py --selftest (builds temporary trees; no repository access)
Exit status: 0 = policy satisfied; 1 = POLICY REJECTION (one or more 'FORBIDDEN:' lines are printed); 2 = internal/usage error (nothing was decided). Callers and tests must
distinguish 1 from 2: a crash is not a refusal.
Rules by path: stock-derived/LOCAL_ONLY/binary-type names, synthetic-build markers, and EVERYTHING under any tests/vectors/ directory except the explicitly permitted
documentation file v10_firmware/tests/vectors/README.md (private behavioural vectors are generated locally and git-ignored; they must never be tracked or distributed).
Rule by content: any file that is binary (contains a NUL byte) and embeds the synthetic-LCD sentinel is refused whatever its name (a renamed synthetic image). Text sources that
merely mention the sentinel (the stub generator, the packaging tools, documentation) are not content-checked.
Paths are normalised before any rule is applied (backslashes -> '/', leading './' and duplicate separators removed, matching is case-insensitive).
There are NO directory-wide exemptions. The only exceptions are PINNED entries: a file is exempt only if its normalised path AND its SHA-256 both match exactly."""
import sys, subprocess, os, re, hashlib, tempfile
VECTORS = r'(^|/)tests/vectors/'     # closed: any file below it is forbidden unless listed in ALLOW_DOC (exact, case-sensitive path)
ALLOW_DOC = {'v10_firmware/tests/vectors/README.md'}
SENTINEL = b'DSO2512G-SYNTHETIC-LCD-PLACEHOLDER-NOT-FOR-RELEASE'
BAD = [r'stock_derived/generated/', r'(^|/)LOCAL_ONLY', r'\.(bin|elf|dis|hex|img|dump)$', r'(^|/)app_candidate', r'body\.bin', r'(^|/)app_image[^/]*\.bin$', r'SYNTHETIC_BUILD_NOT_FOR_RELEASE']
PINNED = {   # exact path -> SHA-256; justification beside each entry. Stage 5: the former cal_default_model.bin pin was removed (that file is no longer tracked; the vectors directory is closed)
    'manifests/r8_1/gen3_append.bin': 'ef810aaa0df8051290b44a92277433dd910f68de2d1306970ce63b30a939d21a',            # frozen R8.1 payload (7,296 B), compiled from this project's own source; approved provenance
}
HERE = os.path.dirname(os.path.abspath(__file__))
def norm(p): return re.sub(r'/+', '/', p.replace('\\', '/')).lstrip('/') if p.startswith('/') else re.sub(r'/+', '/', re.sub(r'^(\./)+', '', p.replace('\\', '/')))
def repo_root():
    return subprocess.run(['git', '-c', 'safe.directory=*', '-C', HERE, 'rev-parse', '--show-toplevel'], capture_output=True, text=True, check=True).stdout.strip()
def files(d):
    if d and not os.path.isdir(d): raise NotADirectoryError('not a directory: ' + d)   # fail closed: a missing directory must never look clean
    if d: return [os.path.relpath(os.path.join(r, f), d) for r, _, fs in os.walk(d) for f in fs], d
    root = repo_root()
    out = subprocess.run(['git', '-c', 'safe.directory=*', '-C', root, 'ls-files', '-z'], capture_output=True, text=True, check=True).stdout
    return [f for f in out.split('\0') if f], root
def reader_for(base):
    return lambda raw: open(os.path.join(base, raw), 'rb').read()
def pinned_ok(rd, n, raw):
    want = PINNED.get(n)
    if want is None: return False
    try: return hashlib.sha256(rd(raw)).hexdigest() == want
    except OSError: return False
def check(lst, base, rd=None):
    """Returns the list of forbidden normalised paths. rd(raw)->bytes reads a file (default: from the directory `base`); an unreadable file raises (never silently passes)."""
    rd = rd or reader_for(base); bad = []
    for raw in lst:
        n = norm(raw)
        if not n: continue
        by_name = any(re.search(p, n, re.I) for p in BAD) or (re.search(VECTORS, n, re.I) is not None and n not in ALLOW_DOC)
        if by_name and not pinned_ok(rd, n, raw): bad.append(n); continue
        if n not in ALLOW_DOC:
            data = rd(raw)
            if b'\0' in data and SENTINEL in data: bad.append(n)   # binary = contains a NUL byte at ANY offset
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
        mk(d, 'v10_firmware/tests/vectors/r11_vectors.txt', b'v'); mk(d, 'v10_firmware/tests/vectors/README.md', b'doc'); mk(d, 'v10_firmware/tests/vectors/readme.md', b'doc'); mk(d, 'other/tests/vectors/notes.txt', b'n')
        mk(d, 'rel/late.dat', b'A' * 20000 + b'\0' + SENTINEL); mk(d, 'rel/image.dat', b'\0\1' + SENTINEL); mk(d, 'src/make_stub.py', b'SENT = "' + SENTINEL + b'"')
        b2 = set(check(['v10_firmware/tests/vectors/r11_vectors.txt', 'v10_firmware/tests/vectors/README.md', 'v10_firmware/tests/vectors/readme.md', 'other/tests/vectors/notes.txt', 'rel/image.dat', 'rel/late.dat', 'src/make_stub.py'], d))
        expect('private vector text file refused', 'v10_firmware/tests/vectors/r11_vectors.txt' in b2)
        expect('vectors README.md (exact permitted documentation) allowed', 'v10_firmware/tests/vectors/README.md' not in b2)
        expect('vectors/readme.md (different case) refused', 'v10_firmware/tests/vectors/readme.md' in b2)
        expect('any other tests/vectors/ directory refused', 'other/tests/vectors/notes.txt' in b2)
        expect('renamed synthetic binary image refused by content', 'rel/image.dat' in b2)
        expect('binary whose first NUL byte is beyond offset 8192 refused by content', 'rel/late.dat' in b2)
        expect('text source mentioning the sentinel allowed', 'src/make_stub.py' not in b2)
        expect('former cal_default_model.bin pin is gone (genuine-looking content now refused)', 'v10_firmware/tests/vectors/cal_default_model.bin' in check(['v10_firmware/tests/vectors/cal_default_model.bin'], d))
    with tempfile.TemporaryDirectory() as d:    # genuine pinned content is accepted only at the exact path
        root = repo_root()
        for rel in PINNED:
            src = os.path.join(root, rel)
            if os.path.exists(src): mk(d, rel, open(src, 'rb').read()); mk(d, 'other/' + rel, open(src, 'rb').read())
        bad = check([os.path.relpath(os.path.join(r, f), d) for r, _, fs in os.walk(d) for f in fs], d)
        expect('pinned exact path+hash accepted', all(rel not in bad for rel in PINNED if os.path.exists(os.path.join(root, rel))))
        expect('pinned content at another path refused', all('other/' + rel in bad for rel in PINNED if os.path.exists(os.path.join(root, rel))))
    print('selftest ' + ('OK' if ok else 'FAILED')); return 0 if ok else 1
def main():
    if len(sys.argv) > 1 and sys.argv[1] == '--selftest': return selftest()
    lst, base = files(sys.argv[1] if len(sys.argv) > 1 else None)
    bad = check(lst, base)
    print('\n'.join('FORBIDDEN: ' + b for b in bad) if bad else 'dist check OK: no stock-derived tables, binaries, private vectors or synthetic images in the tree (name/hash/content policy only)'); return 1 if bad else 0
if __name__ == '__main__':
    try: sys.exit(main())
    except SystemExit: raise
    except BaseException as e:   # an internal failure is NOT a policy rejection
        print('check_dist ERROR (no decision made): %s: %s' % (type(e).__name__, e), file=sys.stderr); sys.exit(2)
