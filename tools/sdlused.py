"""Funciones de SDL que llama el codigo que no es de SDL (Chowdren + juego), por envoltorio dynapi o directas."""
import re, sys, collections
sys.path.insert(0, __file__.rsplit('/', 1)[0])
from x64pe import PE, parse_dis
pe = PE(sys.argv[1]); ins, order = parse_dis(sys.argv[2], pe.base)
real = {}
for l in open(sys.argv[3]):
    n, a = l.split(); real[int(a, 16)] = n
tbl = int(sys.argv[4], 16); names = open(sys.argv[5]).read().split()
wrap = {}
for a in order:
    op, x, t = ins[a]
    if op == 'jmp' and x.startswith('QWORD PTR [rip') and t is not None and tbl <= t < tbl + 8 * len(names) and (t - tbl) % 8 == 0:
        wrap[a] = names[(t - tbl) // 8]
lo = min(list(real) + list(wrap)); hi = max(list(real) + list(wrap))
# rango de SDL: ajustado a funciones .pdata que caen entre lo y hi
print('rango SDL aprox %x-%x' % (lo, hi), 'envoltorios', len(wrap))
used = collections.Counter(); callers = collections.defaultdict(set)
for a in order:
    op, x, t = ins[a]
    tg = None
    if op in ('call', 'jmp') and re.match(r'^0x[0-9a-f]+$', x): tg = int(x, 16) - pe.base
    elif op in ('lea', 'mov') and t is not None: tg = t
    if tg is None: continue
    n = wrap.get(tg)
    if n: used[n] += 1; callers[n].add(a)
print('funciones SDL usadas fuera de SDL:', len(used))
for n, c in sorted(used.items()): print('%s %d' % (n, c))
