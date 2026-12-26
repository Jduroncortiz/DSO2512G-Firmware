#!/usr/bin/env python3
"""Release-specific checksum manifests (Stage 5). The frozen R8.1 file `SHA256SUMS` is a HISTORICAL record and is never regenerated or overwritten; every future release gets its
own, separately named manifest produced by this tool from an exact git revision (tag or commit), never from a working tree (so line-ending settings cannot change the result).

  release_checksums.py generate --rev REV --out MANIFEST     write `<sha256>  <path>` for every file of the tree at REV (sorted by path, LF, sha256sum -c compatible)
                                                              and MANIFEST.sha256 (the manifest's own checksum, to publish beside it). Refuses an existing output file
                                                              and the reserved name SHA256SUMS.
  release_checksums.py verify   --rev REV MANIFEST            recompute from the revision; manifest and tree must match exactly (no missing, extra or changed file)
  release_checksums.py verify   --dir DIR MANIFEST            same for an exported/checked-out directory (use a checkout with core.autocrlf=false)
  release_checksums.py --selftest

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
def cmd_generate(a, repo=ROOT):
    if os.path.basename(a.out) == RESERVED: print('refusing: %s is the frozen R8.1 checksum list and is never overwritten' % RESERVED); return 1
    if os.path.exists(a.out) or os.path.exists(a.out + '.sha256'): print('refusing: output exists (manifests are never overwritten): ' + a.out); return 1
    ents = tree(a.rev, repo); bad = policy_gate(ents, repo)
    if bad: print('\n'.join('FORBIDDEN: ' + b for b in bad)); print('refusing: the tree at %s violates the distribution policy; no manifest written' % a.rev); return 1
    lines = manifest_lines(ents, repo); data = ('\n'.join(lines) + '\n').encode()
    open(a.out, 'wb').write(data); open(a.out + '.sha256', 'w').write('%s  %s\n' % (hashlib.sha256(data).hexdigest(), os.path.basename(a.out)))
    print('wrote %s (%d files) and %s.sha256' % (a.out, len(lines), a.out)); return 0
def cmd_verify(a, repo=ROOT):
    want = [l for l in open(a.manifest, 'rb').read().decode().split('\n') if l]
    got = manifest_lines(tree(a.rev, repo), repo) if a.rev else dir_lines(a.dir)
    w, g = set(want), set(got); ok = True
    for l in sorted(w - g): print('MISMATCH/MISSING in tree: ' + l); ok = False
    for l in sorted(g - w): print('EXTRA/CHANGED vs manifest: ' + l); ok = False
    if len(want) != len(w): print('duplicate manifest lines'); ok = False
    print('verify OK (%d files)' % len(got) if ok else 'verify FAILED'); return 0 if ok else 1
def selftest():
    ok = True
    def expect(n, c):
        nonlocal ok; print(('PASS ' if c else 'FAIL ') + n); ok = ok and c
    def run(argv, repo): 
        p = argparse.Namespace(**argv); return (cmd_generate if 'out' in argv else cmd_verify)(p, repo)
    import io, contextlib
    def quiet(f, *x):
        with contextlib.redirect_stdout(io.StringIO()) as b: r = f(*x)
        return r, b.getvalue()
    with tempfile.TemporaryDirectory() as d:
        g = lambda *a: subprocess.run(['git', '-c', 'safe.directory=*', '-c', 'user.name=t', '-c', 'user.email=t@t', '-C', d] + list(a), check=True, capture_output=True)
        g('init', '-q'); os.makedirs(os.path.join(d, 'src')); open(os.path.join(d, 'src', 'a.c'), 'w').write('int a;\n'); open(os.path.join(d, 'README.md'), 'w').write('r\n')
        g('add', '-A'); g('commit', '-qm', 'one'); g('tag', 'rel1')
        out = os.path.join(d, '..', 'sel_manifest.txt'); out = os.path.abspath(out)
        for p in (out, out + '.sha256'):
            if os.path.exists(p): os.remove(p)
        r, _ = quiet(cmd_generate, argparse.Namespace(rev='rel1', out=out), d); expect('generate succeeds', r == 0)
        expect('manifest checksum file written', os.path.exists(out + '.sha256'))
        r, _ = quiet(cmd_generate, argparse.Namespace(rev='rel1', out=out), d); expect('existing manifest is never overwritten', r == 1)
        r, _ = quiet(cmd_generate, argparse.Namespace(rev='rel1', out=os.path.join(d, '..', 'SHA256SUMS')), d); expect('reserved frozen name SHA256SUMS refused', r == 1)
        r, _ = quiet(cmd_verify, argparse.Namespace(rev='rel1', dir=None, manifest=out), d); expect('verify against the revision succeeds', r == 0)
        dd = tempfile.mkdtemp(); subprocess.run(['git', '-c', 'safe.directory=*', '-C', d, 'archive', 'rel1', '-o', os.path.join(dd, 'x.tar')], check=True); subprocess.run(['tar', '-xf', os.path.join(dd, 'x.tar'), '-C', dd]); os.remove(os.path.join(dd, 'x.tar'))
        r, _ = quiet(cmd_verify, argparse.Namespace(rev=None, dir=dd, manifest=out), d); expect('verify an exported directory succeeds', r == 0)
        open(os.path.join(dd, 'src', 'a.c'), 'a').write('x'); r, o = quiet(cmd_verify, argparse.Namespace(rev=None, dir=dd, manifest=out), d); expect('modified file detected', r == 1 and 'src/a.c' in o)
        open(os.path.join(d, 'extra.txt'), 'w').write('e'); g('add', '-A'); g('commit', '-qm', 'two'); g('tag', 'rel2')
        r, o = quiet(cmd_verify, argparse.Namespace(rev='rel2', dir=None, manifest=out), d); expect('extra file in a different revision detected', r == 1 and 'extra.txt' in o)
        open(os.path.join(d, 'rel.dat'), 'wb').write(b'\0\1DSO2512G-SYNTHETIC-LCD-PLACEHOLDER-NOT-FOR-RELEASE'); g('add', '-A'); g('commit', '-qm', 'three'); g('tag', 'rel3')
        out3 = os.path.abspath(os.path.join(d, '..', 'sel_manifest3.txt'))
        r, o = quiet(cmd_generate, argparse.Namespace(rev='rel3', out=out3), d); expect('synthetic binary under an innocuous name refused', r == 1 and 'rel.dat' in o and not os.path.exists(out3))
        os.makedirs(os.path.join(d, 'v10_firmware/tests/vectors')); open(os.path.join(d, 'v10_firmware/tests/vectors/r11_vectors.txt'), 'w').write('v'); os.remove(os.path.join(d, 'rel.dat')); g('add', '-A'); g('commit', '-qm', 'four'); g('tag', 'rel4')
        out4 = os.path.abspath(os.path.join(d, '..', 'sel_manifest4.txt'))
        r, o = quiet(cmd_generate, argparse.Namespace(rev='rel4', out=out4), d); expect('tracked private vector refused', r == 1 and 'r11_vectors.txt' in o and not os.path.exists(out4))
        for p in (out, out + '.sha256'): os.remove(p)
    print('selftest ' + ('OK' if ok else 'FAILED')); return 0 if ok else 1
def main():
    ap = argparse.ArgumentParser(add_help=True); ap.add_argument('--selftest', action='store_true'); sub = ap.add_subparsers(dest='cmd')
    g = sub.add_parser('generate'); g.add_argument('--rev', required=True); g.add_argument('--out', required=True)
    v = sub.add_parser('verify'); v.add_argument('--rev'); v.add_argument('--dir'); v.add_argument('manifest')
    a = ap.parse_args()
    if a.selftest: return selftest()
    if a.cmd == 'generate': return cmd_generate(a)
    if a.cmd == 'verify':
        if bool(a.rev) == bool(a.dir): print('verify needs exactly one of --rev / --dir'); return 2
        return cmd_verify(a)
    print(__doc__); return 2
if __name__ == '__main__':
    try: sys.exit(main())
    except SystemExit: raise
    except BaseException as e: print('release_checksums ERROR: %s: %s' % (type(e).__name__, e), file=sys.stderr); sys.exit(2)
