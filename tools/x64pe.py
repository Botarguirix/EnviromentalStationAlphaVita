"""PE x64 (Windows): secciones, relocs DIR64, funciones de .pdata con fragmentos encadenados,
y lectura del desensamblado de objdump. Herramienta propia: no contiene nada del juego."""
import re, struct

class PE:
    def __init__(self, path):
        d = self.d = open(path, 'rb').read()
        pe = struct.unpack_from('<I', d, 0x3c)[0]
        nsec = struct.unpack_from('<H', d, pe + 6)[0]; so = struct.unpack_from('<H', d, pe + 20)[0]
        opt = pe + 24
        self.base = struct.unpack_from('<Q', d, opt + 24)[0]
        self.imgsize = struct.unpack_from('<I', d, opt + 56)[0]
        self.entry = struct.unpack_from('<I', d, opt + 16)[0]
        self.dirs = [struct.unpack_from('<II', d, opt + 112 + 8 * i) for i in range(16)]
        self.secs = []
        for i in range(nsec):
            nm, vs, va, rs, ra = struct.unpack_from('<8sIIII', d, opt + so + 40 * i)
            ch = struct.unpack_from('<I', d, opt + so + 40 * i + 36)[0]
            self.secs.append((nm.rstrip(b'\0').decode(), va, vs, ra, rs, ch))
        t = [s for s in self.secs if s[0] == '.text'][0]
        self.text = (t[1], t[1] + t[2])
        self._relocs()
        self._pdata()

    def off(self, rva):
        for nm, va, vs, ra, rs, ch in self.secs:
            if va <= rva < va + rs: return rva - va + ra
        return None

    def u8(self, rva): return self.d[self.off(rva)]
    def u32(self, rva): return struct.unpack_from('<I', self.d, self.off(rva))[0]
    def i32(self, rva): return struct.unpack_from('<i', self.d, self.off(rva))[0]
    def u64(self, rva): return struct.unpack_from('<Q', self.d, self.off(rva))[0]
    def intext(self, rva): return self.text[0] <= rva < self.text[1]

    def _relocs(self):
        self.relocs = set()
        rva, sz = self.dirs[5]; o = self.off(rva); end = o + sz
        while o < end:
            pg, bs = struct.unpack_from('<II', self.d, o)
            if bs < 8: break
            for i in range((bs - 8) // 2):
                e = struct.unpack_from('<H', self.d, o + 8 + 2 * i)[0]
                if e >> 12 == 10: self.relocs.add(pg + (e & 0xfff))
            o += bs

    def _pdata(self):
        """self.pdata: lista (inicio, fin, unwind). self.parent: fragmento -> funcion raiz."""
        rva, sz = self.dirs[3]; o = self.off(rva)
        self.pdata = [struct.unpack_from('<III', self.d, o + 12 * i) for i in range(sz // 12)]
        self.parent = {}
        for b, e, u in self.pdata:
            p = b; uu = u; seen = 0
            while True:
                if uu & 1: break
                fl = self.u8(uu) >> 3; n = self.u8(uu + 2)
                if not (fl & 4): break
                c = uu + 4 + ((n + 1) & ~1) * 2
                pb, pe_, pu = struct.unpack_from('<III', self.d, self.off(c))
                p, uu = pb, pu; seen += 1
                if seen > 16: break
            if p != b: self.parent[b] = p

    def imports(self):
        """{rva de la ranura IAT: 'DLL!funcion'}"""
        out = {}
        rva, sz = self.dirs[1]; o = self.off(rva)
        while True:
            ilt, ts, fc, nm, iat = struct.unpack_from('<IIIII', self.d, o)
            if not nm: break
            dll = self.d[self.off(nm):self.d.index(b'\0', self.off(nm))].decode()
            p = self.off(ilt or iat); slot = iat
            while True:
                v = struct.unpack_from('<Q', self.d, p)[0]
                if not v: break
                if v >> 63: name = 'ord%d' % (v & 0xffff)
                else:
                    q = self.off(v & 0x7fffffff) + 2; name = self.d[q:self.d.index(b'\0', q)].decode()
                out[slot] = dll + '!' + name; p += 8; slot += 8
            o += 20
        return out


REGNAMES = set('rax rcx rdx rbx rsp rbp rsi rdi eax ecx edx ebx esp ebp esi edi al cl dl bl ax cx dx bx'.split())
INS = re.compile(r'^\s*([0-9a-f]+):\t(.*)$')

def parse_dis(path, base):
    """Admite varios archivos separados por comas: los siguientes sustituyen a los anteriores en sus tramos."""
    paths = path.split(',')
    out, order = _parse_one(paths[0], base)
    for p in paths[1:]:
        try: o2, ord2 = _parse_one(p, base)
        except FileNotFoundError: continue
        # tramos contiguos del archivo de correccion
        blocks = []
        for a in ord2:
            if blocks and a - blocks[-1][1] < 32: blocks[-1][1] = a
            else: blocks.append([a, a])
        # objdump corta el tramo a mitad de instruccion: al final queda un prefijo suelto (rex.W), .byte o (bad).
        # Se quitan del tramo y se conserva la instruccion buena del archivo principal (ESA: 11 tramos, 0x43069e...).
        pos = {a: i for i, a in enumerate(ord2)}
        for blk in blocks:
            while blk[1] >= blk[0] and _basura(o2[blk[1]]):
                del o2[blk[1]]
                i = pos[blk[1]]
                blk[1] = ord2[i - 1] if i > 0 else blk[0] - 1
        for b, e in blocks:
            for a in [x for x in order if b <= x <= e]: del out[a]
        out.update(o2)
        order = sorted(out)
    return out, order


def _basura(ent):
    """Final cortado de un tramo: .byte, (bad) o un prefijo sin instruccion detras (no 'lock cmpxchg ...')."""
    op, args = ent[0], (ent[1] or '').strip()
    if op in ('.byte', '(bad)'): return True
    return not args and (op.startswith('rex') or op in ('data16', 'addr32', 'lock', 'rep', 'repz', 'repnz', 'cs', 'ds', 'fs', 'gs', 'ss', 'es'))


def _parse_one(path, base):
    """objdump -d -M intel --no-show-raw-insn -> {rva: (op, args, absoluto_rip o None, longitud desconocida)}"""
    out = {}; order = []
    for l in open(path, encoding='utf-8', errors='replace'):
        m = INS.match(l)
        if not m: continue
        a = int(m.group(1), 16) - base
        t = m.group(2)
        tgt = None
        if '#' in t:
            t, _, c = t.partition('#')
            mm = re.match(r'\s*0x([0-9a-f]+)', c)
            if mm: tgt = int(mm.group(1), 16) - base
        t = t.split('<')[0].strip()
        op, _, args = t.partition(' ')
        args = args.strip()
        # prefijos como palabra aparte: "rep stos ...", "lock cmpxchg ...", "bnd jmp", "notrack jmp"
        while op in ('rep', 'repz', 'repe', 'repnz', 'repne', 'lock', 'bnd', 'notrack', 'data16', 'cs', 'ds', 'es', 'ss', 'fs', 'gs', 'addr32') and args and not args.startswith(','):
            op2, _, args2 = args.partition(' ')
            if op2 in ('nop', 'cs', 'ds') and op in ('data16', 'cs', 'ds'):   # rellenos de MSVC
                op, args = 'nop', ''
                break
            if op in ('bnd', 'notrack', 'ds', 'cs', 'addr32'): op = op2
            else: op = op + ' ' + op2
            args = args2.strip()
        if op.startswith('data16') and 'nop' in args.split()[:3]: op, args = 'nop', ''
        if op.startswith('rex') and args and re.match(r'^[a-z]', args) and not args.startswith(('rex',)):
            op2, _, args2 = args.partition(' ')
            if re.match(r'^[a-z][a-z0-9]*$', op2) and op2 not in REGNAMES: op, args = op2, args2.strip()
        out[a] = (op, args, tgt)
        order.append(a)
    return out, order
