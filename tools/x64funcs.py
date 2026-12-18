"""Lista de funciones del PE x64: raices de .pdata (con sus fragmentos), destinos de call directos,
punteros a codigo de .reloc. Uso: x64funcs.py EXE DIS SALIDA.tsv"""
import sys, re, collections
sys.path.insert(0, __file__.rsplit('/', 1)[0] if '/' in __file__ else '.')
from x64pe import PE, parse_dis
pe = PE(sys.argv[1]); ins, order = parse_dis(sys.argv[2], pe.base)
roots = set(b for b, e, u in pe.pdata if b not in pe.parent)
calls = collections.Counter()
for a in order:
    op, x, t = ins[a]
    if op == 'call' and re.match(r'^0x[0-9a-f]+$', x): calls[int(x, 16) - pe.base] += 1
relptr = set()
for r in pe.relocs:
    v = pe.u64(r) - pe.base if pe.off(r) is not None else None
    if v is not None and pe.intext(v): relptr.add(v)
lea = set(t for a in order for op, x, t in [ins[a]] if t is not None and pe.intext(t) and op == 'lea')
# destinos de jmp directos fuera de toda region de .pdata: funciones hoja a las que se llega por cola
import bisect
pb = sorted((b, e) for b, e, u in pe.pdata); pstarts = [b for b, e in pb]
def inpdata(a):
    i = bisect.bisect_right(pstarts, a) - 1
    return i >= 0 and pb[i][0] <= a < pb[i][1]
jmps = set()
for a in order:
    op, x, t = ins[a]
    if (op == 'jmp' or (op.startswith('j') and len(op) <= 4)) and re.match(r'^0x[0-9a-f]+$', x):
        tg = int(x, 16) - pe.base
        if pe.intext(tg) and not inpdata(tg) and tg in ins and (inpdata(a) or pe.d[pe.off(tg - 1)] == 0xcc or tg % 16 == 0):
            jmps.add(tg)
print('destinos de jmp fuera de .pdata', len(jmps))
starts = roots | set(calls) | relptr | lea | jmps
frag = set(pe.parent)
starts -= frag
bad = [s for s in starts if s not in ins]
print('raices pdata', len(roots), 'fragmentos', len(frag), 'destinos call', len(calls),
      'sin pdata', len(set(calls) - roots - frag), 'punteros reloc a codigo', len(relptr),
      'lea a codigo', len(lea), 'total entradas', len(starts), 'entradas desalineadas en el barrido', len(bad))
print('call a mitad de fragmento', len(set(calls) & frag), 'reloc a fragmento', len(relptr & frag))
with open(sys.argv[3], 'w') as f:
    for s in sorted(starts): f.write('%x\t%s\n' % (s, 'p' if s in roots else ('c' if s in calls else 'r')))
    for s in sorted(frag): f.write('%x\tf%x\n' % (s, pe.parent[s]))
open(sys.argv[3] + '.bad', 'w').write('\n'.join('%x' % b for b in sorted(bad)))
