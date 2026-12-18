"""Resumen de un PE x64: secciones, funciones (.pdata), importaciones, relocs."""
import struct, sys, collections
f = open(sys.argv[1], 'rb').read()
pe = struct.unpack_from('<I', f, 0x3c)[0]
nsec = struct.unpack_from('<H', f, pe+6)[0]; so = struct.unpack_from('<H', f, pe+20)[0]
opt = pe+24; base = struct.unpack_from('<Q', f, opt+24)[0]
dd = opt+112
dirs = [struct.unpack_from('<II', f, dd+8*i) for i in range(16)]
secs = []
for i in range(nsec):
    nm, vs, va, rs, ra = struct.unpack_from('<8sIIII', f, opt+so+40*i)
    secs.append((nm.rstrip(b'\0').decode(), va, vs, ra, rs))
def off(rva):
    for nm, va, vs, ra, rs in secs:
        if va <= rva < va+max(vs, rs): return rva-va+ra
    raise ValueError(hex(rva))
print('imagebase', hex(base))
for s in secs: print('sec', s[0], hex(s[1]), s[2])
# pdata
pva, psz = dirs[3]; n = psz//12
fr = [struct.unpack_from('<III', f, off(pva)+12*i) for i in range(n)]
sizes = [e-b for b, e, u in fr]
print('funciones .pdata', n, 'bytes', sum(sizes), 'max', max(sizes))
big = sorted(fr, key=lambda t: t[0]-t[1])[:15]
for b, e, u in big: print('  grande', hex(base+b), e-b)
# imports
iva, isz = dirs[1]; o = off(iva); cnt = collections.Counter(); names = []
while True:
    ilt, ts, fc, nm, iat = struct.unpack_from('<IIIII', f, o)
    if not nm: break
    dll = f[off(nm):f.index(b'\0', off(nm))].decode(); p = off(ilt or iat)
    while True:
        v = struct.unpack_from('<Q', f, p)[0]
        if not v: break
        if v >> 63: names.append((dll, 'ord%d' % (v & 0xffff)))
        else:
            q = off(v & 0x7fffffff)+2; names.append((dll, f[q:f.index(b'\0', q)].decode()))
        cnt[dll] += 1; p += 8
    o += 20
print('importaciones', len(names), dict(cnt))
if len(sys.argv) > 2:
    open(sys.argv[2], 'w').write('\n'.join('%s!%s' % x for x in names))
# relocs
rva, rsz = dirs[5]; o = off(rva); end = o+rsz; t = collections.Counter()
while o < end:
    pg, bs = struct.unpack_from('<II', f, o)
    if bs == 0: break
    for i in range((bs-8)//2):
        e = struct.unpack_from('<H', f, o+8+2*i)[0]; t[e >> 12] += 1
    o += bs
print('relocs', dict(t))
