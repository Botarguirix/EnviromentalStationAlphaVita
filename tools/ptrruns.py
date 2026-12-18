"""Tramos largos de punteros a codigo consecutivos en los datos (vtables, tabla dynapi de SDL)."""
import sys
sys.path.insert(0, __file__.rsplit('/', 1)[0] if '/' in __file__ else 'tools')
from x64pe import PE
pe = PE(sys.argv[1]); minlen = int(sys.argv[2]) if len(sys.argv) > 2 else 200
rs = sorted(r for r in pe.relocs if not pe.intext(r))
runs = []; cur = []
for r in rs:
    v = pe.u64(r) - pe.base if pe.off(r) is not None else -1
    code = pe.intext(v)
    if cur and r == cur[-1][0] + 8 and code: cur.append((r, v))
    else:
        if len(cur) >= minlen: runs.append(cur)
        cur = [(r, v)] if code else []
if len(cur) >= minlen: runs.append(cur)
for c in runs: print('tramo %x len %d primero->%x' % (c[0][0], len(c), c[0][1]))
