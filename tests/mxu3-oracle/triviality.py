#!/usr/bin/env python3
"""List builtins whose recorded outputs are all identical or all zero (weak tests)."""
import os, sys
d = sys.argv[1]
weak = []
for f in sorted(os.listdir(d)):
    if not f.endswith('.txt'): continue
    vals = set(); allzero = True
    for l in open(os.path.join(d, f), errors='replace'):
        v = l.rstrip('\n').partition(': ')[2]
        vals.add(v)
        if v.strip('0 ') != '': allzero = False
    if len(vals) <= 1 or allzero:
        weak.append((f[:-4], len(vals), allzero))
print(len(weak), 'weak:', ' '.join(f"{n}({'zero' if z else 'const'})" for n, k, z in weak))
