"""Mapa nombre de SDL -> rva de la funcion _REAL, leyendo initialize_jumptable (lea reg,[rip+REAL];
mov [rip+tabla+8*i],reg) y la lista dynapi de Windows. Uso: sdlmap.py EXE DIS PROCS.txt TABLA_RVA SALIDA.tsv"""
import re, sys
sys.path.insert(0, __file__.rsplit('/', 1)[0])
from x64pe import PE, parse_dis
pe = PE(sys.argv[1]); ins, order = parse_dis(sys.argv[2], pe.base)
names = open(sys.argv[3]).read().split()
tbl = int(sys.argv[4], 16)
last = {}; got = {}
for a in order:
    op, x, t = ins[a]
    if op == 'lea' and t is not None and pe.intext(t):
        last[x.split(',')[0]] = t
    elif op == 'mov' and t is not None and tbl <= t < tbl + 8 * len(names) and x.startswith('QWORD PTR [rip'):
        r = x.split(',')[1]
        if r in last:
            i = (t - tbl) // 8
            got.setdefault(i, last[r])
print('entradas', len(got), 'de', len(names))
with open(sys.argv[5], 'w') as f:
    for i, n in enumerate(names):
        if i in got: f.write('%s\t%x\n' % (n, got[i]))
