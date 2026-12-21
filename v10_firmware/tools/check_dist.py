#!/usr/bin/env python3
"""Build-separation guard (R19, made launch-directory independent in R21): fails if the tracked tree (git ls-files of the WHOLE repository) or a given directory contains
tier-3 material (stock-derived tables or binaries embedding them). Always evaluates the repository root, so the result is the same from the root and from v10_firmware/.
Usage: check_dist.py [DIR]   (default: git ls-files of the repository containing this script)
Exceptions: ALLOW_PATHS (directory patterns, none for binaries) and PINNED, a hash-pinned list of individually approved frozen artifacts: a file is exempt only if its path AND
SHA-256 both match (frozen R8.1 extension payload, compiled from this project's own source, see LICENSE_SCOPE.md / COMPATIBILITY.md). Any other .bin stays forbidden."""
import sys, subprocess, os, re, hashlib
BAD = [r'stock_derived/generated/', r'(^|/)LOCAL_ONLY', r'\.(bin|elf|dis|hex|img|dump)$', r'(^|/)app_candidate', r'body\.bin', r'(^|/)app_image[^/]*\.bin$']
ALLOW = [r'^arm_build/', r'/vectors/']      # directory patterns; none for binaries
PINNED = {'manifests/r8_1/gen3_append.bin': 'ef810aaa0df8051290b44a92277433dd910f68de2d1306970ce63b30a939d21a'}   # frozen R8.1 payload (7,296 B), approved provenance
HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = subprocess.run(['git', '-c', 'safe.directory=*', '-C', HERE, 'rev-parse', '--show-toplevel'], capture_output=True, text=True, check=True).stdout.strip()
def files(d):
    if d: return [os.path.relpath(os.path.join(r, f), d) for r, _, fs in os.walk(d) for f in fs], d
    return subprocess.run(['git', '-c', 'safe.directory=*', '-C', ROOT, 'ls-files'], capture_output=True, text=True, check=True).stdout.split('\n'), ROOT
def pinned_ok(base, f):
    if f not in PINNED: return False
    try: return hashlib.sha256(open(os.path.join(base, f), 'rb').read()).hexdigest() == PINNED[f]
    except OSError: return False
lst, base = files(sys.argv[1] if len(sys.argv) > 1 else None)
bad = [f for f in lst if f and any(re.search(p, f) for p in BAD) and not any(re.search(p, f) for p in ALLOW) and not pinned_ok(base, f)]
print('\n'.join('FORBIDDEN: ' + b for b in bad) if bad else 'dist check OK: no stock-derived tables or binaries in the tree'); sys.exit(1 if bad else 0)
