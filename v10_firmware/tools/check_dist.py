#!/usr/bin/env python3
"""R19 build-separation guard: fails if the tracked tree (git ls-files) or a given directory contains tier-3 material (stock-derived tables or binaries embedding them).
Usage: check_dist.py [DIR]   (default: git ls-files of the current repo)"""
import sys, subprocess, os, re
BAD = [r'stock_derived/generated/', r'(^|/)LOCAL_ONLY', r'\.(bin|elf|dis|hex|img|dump)$', r'(^|/)app_candidate', r'body\.bin', r'(^|/)app_image[^/]*\.bin$']
ALLOW = [r'^arm_build/', r'/vectors/']      # none expected; kept explicit
def files(d):
    if d: return [os.path.relpath(os.path.join(r, f), d) for r, _, fs in os.walk(d) for f in fs]
    return subprocess.run(['git', 'ls-files'], capture_output=True, text=True, check=True).stdout.split('\n')
bad = [f for f in files(sys.argv[1] if len(sys.argv) > 1 else None) if f and any(re.search(p, f) for p in BAD) and not any(re.search(p, f) for p in ALLOW)]
print('\n'.join('FORBIDDEN: ' + b for b in bad) if bad else 'dist check OK: no stock-derived tables or binaries in the tree'); sys.exit(1 if bad else 0)
