#!/usr/bin/env python3
"""Release-specific checksum manifests (Stage 5). The frozen R8.1 file `SHA256SUMS` is a HISTORICAL record and is never regenerated or overwritten; every future release gets its
own, separately named manifest produced by this tool from an exact git revision (tag or commit), never from a working tree (so line-ending settings cannot change the result).

  release_checksums.py generate --rev REV --out MANIFEST     write `<sha256>  <path>` for every file of the tree at REV (sorted by path, LF, sha256sum -c compatible)
                                                              and MANIFEST.sha256 (the manifest's own checksum, to publish beside it). Outputs are created exclusively
                                                              (never overwritten; files of other invocations are never touched) and the name SHA256SUMS is reserved.
  release_checksums.py verify   --rev REV MANIFEST            recompute from the revision; manifest and tree must match exactly (no missing, extra or changed file)
  release_checksums.py verify   --dir DIR MANIFEST            same for an exported/checked-out directory (use a checkout with core.autocrlf=false)
  release_checksums.py --selftest             (one private temporary directory, removed afterwards; safe to run concurrently)
  release_checksums.py --selftest-isolation   (plants pre-existing files, runs concurrent self-tests, proves nothing outside is touched)

Policy gate: generation refuses a tree that violates v10_firmware/tools/check_dist.py (stock-derived names, binaries other than pinned ones, private vectors, synthetic-LCD
images by content), so a synthetic or private artifact cannot be sealed into a release manifest. Exit status: 0 ok, 1 policy rejection or mismatch, 2 usage/internal error.
This is a name/hash/content policy and an integrity list: it is not a licensing review and not a substitute for physical qualification."""
import sys, os, subprocess, hashlib, argparse, importlib.util, tempfile
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(HERE)
RESERVED = 'SHA256SUMS'
def git(args, cwd, raw=False):
    r = subprocess.run(['git', '-c', 'safe.directory=*', '-C', cwd] + args, capture_output=True)
    if r.returncode: raise RuntimeError('git %s failed: %s' % (' '.join(args), r.stderr.decode(errors='replace').strip()))
    return r.stdout if raw else r.stdout.decode()
def load_policy():
    spec = importlib.util.spec_from_file_location('check_dist', os.path.join(ROOT, 'v10_firmware', 'tools', 'check_dist.py'))
    m = importlib.util.module_from_spec(spec); spec.loader.exec_module(m); return m
def tree(rev, repo):
    out = git(['ls-tree', '-r', '-z', '--full-tree', rev], repo, raw=True); ents = {}
    for rec in out.split(b'\0'):
        if not rec: continue
        meta, path = rec.split(b'\t', 1); mode, typ, oid = meta.decode().split()
        if typ != 'blob': raise RuntimeError('unsupported tree entry (%s %s): %s' % (mode, typ, path.decode(errors='replace')))
        ents[path.decode('utf-8')] = oid
    if not ents: raise RuntimeError('empty tree at ' + rev)
    return ents
def blob(repo, oid): return git(['cat-file', 'blob', oid], repo, raw=True)
def manifest_lines(ents, repo):
    return ['%s  %s' % (hashlib.sha256(blob(repo, oid)).hexdigest(), p) for p, oid in sorted(ents.items(), key=lambda kv: kv[0].encode('utf-8'))]
SENT = b'DSO2512G-SYNTHETIC-LCD-PLACEHOLDER-NOT-FOR-RELEASE'
def policy_gate(ents, repo):
    pol = load_policy(); oidmap = ents
    bad = pol.check(list(ents), repo, rd=lambda p: blob(repo, oidmap[p]))
    return bad
def dir_lines(d):
    ents = {}
    for r, _, fs in os.walk(d):
        for f in fs:
            p = os.path.join(r, f); rel = os.path.relpath(p, d).replace(os.sep, '/')
            if rel.startswith('.git/'): continue
            ents[rel] = hashlib.sha256(open(p, 'rb').read()).hexdigest()
    return ['%s  %s' % (h, p) for p, h in sorted(ents.items(), key=lambda kv: kv[0].encode('utf-8'))]
def create_exclusive(paths_and_data):
    """Create every file with exclusive creation ('x': fails if the path exists, never overwrites, race-free). Only files THIS call created are rolled back on failure; a path
    that already existed (e.g. another invocation's output) is never touched. Returns None on success or an error string."""
    made = []
    try:
        for path, data in paths_and_data:
            with open(path, 'xb') as f:
                made.append(path); f.write(data)
    except BaseException as e:
        for q in made:
            try: os.remove(q)
            except OSError: pass
        return ('output exists, nothing written: ' + str(getattr(e, 'filename', path))) if isinstance(e, FileExistsError) else 'cannot write outputs (%s: %s); files created by this call were removed' % (type(e).__name__, e)
    return None
def cmd_generate(a, repo=None):
    repo = repo or getattr(a, 'repo', None) or ROOT
    if os.path.basename(a.out) == RESERVED: print('refusing: %s is the frozen R8.1 checksum list and is never overwritten' % RESERVED); return 1
    ents = tree(a.rev, repo); bad = policy_gate(ents, repo)
    if bad: print('\n'.join('FORBIDDEN: ' + b for b in bad)); print('refusing: the tree at %s violates the distribution policy; no manifest written' % a.rev); return 1
    lines = manifest_lines(ents, repo); data = ('\n'.join(lines) + '\n').encode()
    err = create_exclusive([(a.out, data), (a.out + '.sha256', ('%s  %s\n' % (hashlib.sha256(data).hexdigest(), os.path.basename(a.out))).encode())])
    if err: print('refusing: ' + err); return 1
    print('wrote %s (%d files) and %s.sha256' % (a.out, len(lines), a.out)); return 0
def cmd_verify(a, repo=None):
    repo = repo or getattr(a, 'repo', None) or ROOT
    want = [l for l in open(a.manifest, 'rb').read().decode().split('\n') if l]
    got = manifest_lines(tree(a.rev, repo), repo) if a.rev else dir_lines(a.dir)
    w, g = set(want), set(got); ok = True
    for l in sorted(w - g): print('MISMATCH/MISSING in tree: ' + l); ok = False
    for l in sorted(g - w): print('EXTRA/CHANGED vs manifest: ' + l); ok = False
    if len(want) != len(w): print('duplicate manifest lines'); ok = False
    print('verify OK (%d files)' % len(got) if ok else 'verify FAILED'); return 0 if ok else 1
def selftest():
    """All state lives in ONE unique temporary directory created by this invocation (repo, export, manifests); nothing outside it is read-modified or deleted, and it is removed
    on success and on failure. Every subprocess exit status is checked. Safe to run concurrently."""
    import io, contextlib
    ok = True
    def expect(n, c):
        nonlocal ok; print(('PASS ' if c else 'FAIL ') + n); ok = ok and c
    def quiet(f, *x):
        with contextlib.redirect_stdout(io.StringIO()) as b: r = f(*x)
        return r, b.getvalue()
    def NS(**k): return argparse.Namespace(**k)
    with tempfile.TemporaryDirectory(prefix='release_checksums_selftest_') as P:
        d = os.path.join(P, 'repo'); os.makedirs(d); X = os.path.join(P, 'export'); os.makedirs(X); O = os.path.join(P, 'out'); os.makedirs(O)
        def g(*a): return subprocess.run(['git', '-c', 'safe.directory=*', '-c', 'user.name=t', '-c', 'user.email=t@t', '-C', d] + list(a), check=True, capture_output=True)
        g('init', '-q'); os.makedirs(os.path.join(d, 'src')); open(os.path.join(d, 'src', 'a.c'), 'w').write('int a;\n'); open(os.path.join(d, 'README.md'), 'w').write('r\n')
        g('add', '-A'); g('commit', '-qm', 'one'); g('tag', 'rel1')
        out = os.path.join(O, 'm.txt')
        r, _ = quiet(cmd_generate, NS(rev='rel1', out=out, repo=d)); expect('generate succeeds', r == 0)
        expect('manifest checksum file written', os.path.exists(out + '.sha256'))
        before = open(out, 'rb').read()
        r, _ = quiet(cmd_generate, NS(rev='rel1', out=out, repo=d)); expect('existing manifest is never overwritten', r == 1 and open(out, 'rb').read() == before)
        out2 = os.path.join(O, 'only_companion.txt'); open(out2 + '.sha256', 'w').write('someone else\n')
        r, o = quiet(cmd_generate, NS(rev='rel1', out=out2, repo=d)); expect('existing companion checksum is never overwritten, and the manifest created by this call is rolled back', r == 1 and open(out2 + '.sha256').read() == 'someone else\n' and not os.path.exists(out2))
        out3 = os.path.join(O, 'only_manifest.txt'); open(out3, 'w').write('someone else\n')
        r, _ = quiet(cmd_generate, NS(rev='rel1', out=out3, repo=d)); expect('existing manifest alone: refused, its content kept, no companion created', r == 1 and open(out3).read() == 'someone else\n' and not os.path.exists(out3 + '.sha256'))
        r, _ = quiet(cmd_generate, NS(rev='rel1', out=os.path.join(O, 'SHA256SUMS'), repo=d)); expect('reserved frozen name SHA256SUMS refused', r == 1 and not os.path.exists(os.path.join(O, 'SHA256SUMS')))
        r, _ = quiet(cmd_verify, NS(rev='rel1', dir=None, manifest=out, repo=d)); expect('verify against the revision succeeds', r == 0)
        g('archive', 'rel1', '-o', os.path.join(P, 'x.tar')); subprocess.run(['tar', '-xf', os.path.join(P, 'x.tar'), '-C', X], check=True, capture_output=True)
        r, _ = quiet(cmd_verify, NS(rev=None, dir=X, manifest=out, repo=d)); expect('verify an exported directory succeeds', r == 0)
        open(os.path.join(X, 'src', 'a.c'), 'a').write('x'); r, o = quiet(cmd_verify, NS(rev=None, dir=X, manifest=out, repo=d)); expect('modified file detected', r == 1 and 'src/a.c' in o)
        open(os.path.join(d, 'extra.txt'), 'w').write('e'); g('add', '-A'); g('commit', '-qm', 'two'); g('tag', 'rel2')
        r, o = quiet(cmd_verify, NS(rev='rel2', dir=None, manifest=out, repo=d)); expect('extra file in a different revision detected', r == 1 and 'extra.txt' in o)
        # concurrent creation of the same output: exactly one invocation wins; the result is a complete, valid manifest; no stray files
        outc = os.path.join(O, 'race.txt'); me = os.path.abspath(__file__)
        ps = [subprocess.Popen([sys.executable, '-I', me, 'generate', '--repo', d, '--rev', 'rel2', '--out', outc], stdout=subprocess.PIPE, stderr=subprocess.PIPE) for _ in range(6)]
        rcs = [p.wait() for p in ps]; [p.stdout.close() or p.stderr.close() for p in ps]
        expect('concurrent creation: exactly one of 6 invocations succeeded, the others refused (rc 1)', sorted(rcs) == [0, 1, 1, 1, 1, 1])
        r, _ = quiet(cmd_verify, NS(rev='rel2', dir=None, manifest=outc, repo=d))
        expect('concurrent creation: the surviving manifest is complete and valid, with its checksum file', r == 0 and os.path.exists(outc + '.sha256') and sorted(f for f in os.listdir(O) if f.startswith('race')) == ['race.txt', 'race.txt.sha256'])
        # policy gate: names and contents, including a NUL byte far beyond offset 8192
        open(os.path.join(d, 'rel.dat'), 'wb').write(b'\0\1' + SENT); g('add', '-A'); g('commit', '-qm', 'three'); g('tag', 'rel3')
        o3 = os.path.join(O, 'm3.txt'); r, o = quiet(cmd_generate, NS(rev='rel3', out=o3, repo=d)); expect('synthetic binary under an innocuous name refused', r == 1 and 'rel.dat' in o and not os.path.exists(o3))
        os.remove(os.path.join(d, 'rel.dat')); open(os.path.join(d, 'late.dat'), 'wb').write(b'A' * 20000 + b'\0' + SENT); g('add', '-A'); g('commit', '-qm', 'late'); g('tag', 'rel3b')
        o3b = os.path.join(O, 'm3b.txt'); r, o = quiet(cmd_generate, NS(rev='rel3b', out=o3b, repo=d)); expect('synthetic binary whose first NUL byte is beyond offset 8192 refused', r == 1 and 'late.dat' in o and not os.path.exists(o3b))
        os.remove(os.path.join(d, 'late.dat')); os.makedirs(os.path.join(d, 'v10_firmware/tests/vectors')); open(os.path.join(d, 'v10_firmware/tests/vectors/r11_vectors.txt'), 'w').write('v'); g('add', '-A'); g('commit', '-qm', 'four'); g('tag', 'rel4')
        o4 = os.path.join(O, 'm4.txt'); r, o = quiet(cmd_generate, NS(rev='rel4', out=o4, repo=d)); expect('tracked private vector refused', r == 1 and 'r11_vectors.txt' in o and not os.path.exists(o4))
        os.remove(os.path.join(d, 'v10_firmware/tests/vectors/r11_vectors.txt')); open(os.path.join(d, 'src', 'stub.py'), 'wb').write(b'SENT = "' + SENT + b'"\n'); g('add', '-A'); g('commit', '-qm', 'five'); g('tag', 'rel5')
        o5 = os.path.join(O, 'm5.txt'); r, o = quiet(cmd_generate, NS(rev='rel5', out=o5, repo=d)); expect('text source that merely mentions the sentinel is accepted', r == 0)
    expect('temporary directory removed after the run', not os.path.exists(P))
    print('selftest ' + ('OK' if ok else 'FAILED')); return 0 if ok else 1
def selftest_isolation():
    """Plants pre-existing files (including the names an earlier implementation deleted) in a disposable TMPDIR, runs several self-tests concurrently, and requires: all succeed,
    every planted file is byte-identical afterwards, and nothing else is left behind."""
    ok = True
    with tempfile.TemporaryDirectory(prefix='rc_isolation_') as B:
        planted = {}
        for n in ('sel_manifest.txt', 'sel_manifest.txt.sha256', 'sel_manifest3.txt', 'sel_manifest4.txt', 'm.txt', 'race.txt', 'x.tar'): 
            planted[n] = ('precious ' + n).encode(); open(os.path.join(B, n), 'wb').write(planted[n])
        os.makedirs(os.path.join(B, 'keepdir')); open(os.path.join(B, 'keepdir', 'f'), 'wb').write(b'k'); planted['keepdir/f'] = b'k'
        env = dict(os.environ, TMPDIR=B, TEMP=B, TMP=B); me = os.path.abspath(__file__)
        ps = [subprocess.Popen([sys.executable, '-I', me, '--selftest'], env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT) for _ in range(4)]
        res = [(p.communicate()[0].decode(), p.returncode) for p in ps]
        c1 = all(rc == 0 and 'selftest OK' in o for o, rc in res); print(('PASS ' if c1 else 'FAIL ') + '4 concurrent self-tests all succeed'); ok &= c1
        c2 = all(os.path.exists(os.path.join(B, n)) and open(os.path.join(B, n), 'rb').read() == v for n, v in planted.items()); print(('PASS ' if c2 else 'FAIL ') + 'pre-existing files outside the invocation directories are intact'); ok &= c2
        left = sorted(set(os.listdir(B)) - {n.split('/')[0] for n in planted}); c3 = not left; print(('PASS ' if c3 else 'FAIL ') + 'no temporary leftovers' + ('' if c3 else ': ' + str(left))); ok &= c3
    print('selftest-isolation ' + ('OK' if ok else 'FAILED')); return 0 if ok else 1
def main():
    ap = argparse.ArgumentParser(add_help=True); ap.add_argument('--selftest', action='store_true'); ap.add_argument('--selftest-isolation', action='store_true'); sub = ap.add_subparsers(dest='cmd')
    g = sub.add_parser('generate'); g.add_argument('--rev', required=True); g.add_argument('--out', required=True); g.add_argument('--repo', help='git repository (default: this one)')
    v = sub.add_parser('verify'); v.add_argument('--rev'); v.add_argument('--dir'); v.add_argument('--repo'); v.add_argument('manifest')
    a = ap.parse_args()
    if a.selftest: return selftest()
    if a.selftest_isolation: return selftest_isolation()
    if a.cmd == 'generate': return cmd_generate(a)
    if a.cmd == 'verify':
        if bool(a.rev) == bool(a.dir): print('verify needs exactly one of --rev / --dir'); return 2
        return cmd_verify(a)
    print(__doc__); return 2
if __name__ == '__main__':
    try: sys.exit(main())
    except SystemExit: raise
    except BaseException as e: print('release_checksums ERROR: %s: %s' % (type(e).__name__, e), file=sys.stderr); sys.exit(2)
