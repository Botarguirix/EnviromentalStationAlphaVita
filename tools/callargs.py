"""Para cada llamada a los envoltorios SDL indicados, muestra las cadenas de los lea rcx/rdx previos."""
import re, sys
sys.path.insert(0, __file__.rsplit('/', 1)[0])
from x64pe import PE, parse_dis
pe = PE(sys.argv[1]); ins, order = parse_dis(sys.argv[2], pe.base)
tbl = int(sys.argv[3], 16); names = open(sys.argv[4]).read().split(); want = set(sys.argv[5].split(','))
wrap = {}
for a in order:
    op, x, t = ins[a]
    if op == 'jmp' and x.startswith('QWORD PTR [rip') and t is not None and tbl <= t < tbl + 8 * len(names): wrap[a] = names[(t - tbl) // 8]
def cstr(r):
    o = pe.off(r)
    if o is None: return None
    e = pe.d.find(b'\0', o)
    s = pe.d[o:e]
    return s.decode('latin1') if 0 < len(s) < 120 and all(32 <= c < 127 for c in s) else None
idx = {a: i for i, a in enumerate(order)}
for a in order:
    op, x, t = ins[a]
    if op in ('call', 'jmp') and re.match(r'^0x[0-9a-f]+$', x):
        n = wrap.get(int(x, 16) - pe.base)
        if n in want:
            ss = []
            for j in range(idx[a] - 1, max(idx[a] - 12, 0), -1):
                o2, x2, t2 = ins[order[j]]
                if o2 == 'lea' and t2 is not None and cstr(t2): ss.append(x2.split(',')[0] + '=' + repr(cstr(t2)))
                if o2 == 'call': break
            print('%x %s %s' % (a, n, ' '.join(ss)))
