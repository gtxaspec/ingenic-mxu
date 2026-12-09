#!/usr/bin/env python3
"""Per case instruction counts: counts.py MODE SEED ASM  (asm from run.sh, -O2)
Prints case name, instruction count of its function body and the MXU3
shuffle-class mnemonics used; scalar fallbacks show as large counts."""
import re, sys, subprocess
mode, seed, asm = sys.argv[1], sys.argv[2], sys.argv[3]
src = subprocess.run([sys.executable, __file__.replace('counts.py', 'gen.py'), mode, seed], capture_output=True, text=True).stdout
names = re.findall(r'check\("([^"]+)", f(\d+)', src)
fn = {int(i): n for n, i in names}
text = open(asm).read()
for m in re.finditer(r'^f(\d+)(?:\.\w+)*:\n(.*?)\n\t\.end', text, re.S | re.M):
    body = [l.strip() for l in m.group(2).split('\n')]
    ins = [l for l in body if l and not l.startswith(('.', '#')) and not l.endswith(':')]
    ins = [l for l in ins if not l.startswith(('jr', 'nop', 'addiu\t$sp', 'lui', 'lw\t$31'))]
    mn = [l.split()[0] for l in ins]
    vec = [x for x in mn if re.match(r'^(gshuf|ilv|shuf|bsh|repi|mov[wdqo]|bselv|orv|andv|slli|srli|srai|sll|srl|sra)', x)]
    print('%-14s %3d  %s' % (fn[int(m.group(1))], len(ins), ' '.join(vec)))
