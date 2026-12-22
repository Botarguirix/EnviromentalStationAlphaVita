"""Analisis entre funciones para x64c.py: que registros (y que mitad) necesita de verdad cada funcion al entrar.

Con esto x64c genera por funcion una firma propia G_<rva> (solo los argumentos que lee, de 32 bits si nadie mira la mitad
alta) y deja F_<rva> como entrada generica para las llamadas indirectas y la capa nativa.
Tambien marca los guardados de registros conservados (push rbx, movaps [rsp+..],xmm6...) que aun tienen el valor de
entrada: en C son variables locales, asi que ese guardado no lo lee nadie.

Cada registro son 3 granos: B (bits 0-7), L (8-31), H (32-63). Las reglas siempre pecan de conservadoras: una
instruccion sin regla propia usa enteros todos los registros que menciona y no define ninguno."""
import heapq, re
import x64c_defs as D

IX = {r: i for i, r in enumerate(D.R64)}
def B(r): return 1 << (3 * IX[r])
def L(r): return 2 << (3 * IX[r])
def H(r): return 4 << (3 * IX[r])
def LO(r): return 3 << (3 * IX[r])
def ALL(r): return 7 << (3 * IX[r])
def W(o_r, n, hi=0):
    """granos que lee un acceso de n bits"""
    if hi: return L(o_r)
    return B(o_r) if n == 8 else LO(o_r) if n in (16, 32) else ALL(o_r)

XB = 48                                   # xmm0-5: otros 3 granos por registro (bits 0-31, 32-63, 64-127) desde este bit
def XM(i, w=7): return w << (XB + 3 * i) if i < 6 else 0
XMASK = ((1 << 18) - 1) << XB
XARGS = XM(0) | XM(1) | XM(2) | XM(3)     # los que puede llevar una llamada por puntero (ABI)
SRC1 = ('movaps', 'movups', 'movdqa', 'movdqu', 'movapd', 'movupd', 'lddqu', 'movntdqa')
UNARIAS = ('cvtdq2ps', 'cvttps2dq', 'cvtps2dq', 'cvttpd2dq', 'cvtpd2dq', 'cvtpd2ps', 'sqrtps', 'pabsd', 'pabsw', 'pabsb', 'pmovzxbw', 'pmovzxbd',
           'pmovzxwd', 'pmovsxdq', 'pmovsxbd', 'pmovsxwd', 'pmovzxdq', 'pshufd', 'pshuflw', 'pshufhw')

ARGS = ('rcx', 'rdx', 'r8', 'r9')
VOL = ('rax', 'r10', 'r11')
RSP = LO('rsp')
GENERIC = ALL('rcx') | ALL('rdx') | ALL('r8') | ALL('r9') | RSP
ALLVOL = ALL('rax') | ALL('r10') | ALL('r11')
CLOB = ('rcx', 'rdx', 'r8', 'r9', 'r10', 'r11')      # los que puede estropear una llamada
CLOBM = 0
for _r in CLOB: CLOBM |= ALL(_r)
CALLEE = ('rbx', 'rbp', 'rsi', 'rdi', 'r12', 'r13', 'r14', 'r15')
IMPL = {'cmpxchg': ('rax',), 'cmpxchg8b': ('rax', 'rdx', 'rbx', 'rcx'), 'cmpxchg16b': ('rax', 'rdx', 'rbx', 'rcx'),
        'cpuid': ('rax', 'rcx', 'rbx', 'rdx'), 'movs': ('rsi', 'rdi', 'rcx'), 'stos': ('rdi', 'rcx', 'rax'), 'lods': ('rsi', 'rcx', 'rax'),
        'scas': ('rdi', 'rcx', 'rax'), 'cmps': ('rsi', 'rdi', 'rcx'), 'lahf': ('rax',), 'sahf': ('rax',), 'xgetbv': ('rcx', 'rax', 'rdx'),
        'cbw': ('rax',), 'cwde': ('rax',), 'cwd': ('rax', 'rdx'), 'loop': ('rcx',), 'jrcxz': ('rcx',), 'jecxz': ('rcx',),
        'mul': ('rax', 'rdx'), 'div': ('rax', 'rdx'), 'idiv': ('rax', 'rdx')}
SETS = tuple('set' + c for c in D.CC)
CMOVS = tuple('cmov' + c for c in D.CC)
NOPS = ('nop', 'pause', 'fwait', 'lfence', 'mfence', 'sfence', 'prefetchw', 'prefetchnta', 'prefetcht0', 'prefetcht1',
        'prefetcht2', 'endbr64', 'vzeroupper', 'cld', 'std', 'clc', 'stc', 'cmc', 'int3', 'ud2', 'hlt')


class Fn:
    __slots__ = ('order', 'ins', 'succ', 'calls', 'skip', 'mod', 'wr', 'und', 'xw', 'xloc', 'xmv', 'xin')


class Opt:
    def __init__(self, g, flist):
        self.g = g; self.fn = {}; self.inb = {}; self.flist = flist
        self.arity = {}            # imp_*/SDLN_*: granos que lee la funcion nativa (sin entrada = todos)

    # ---------------------------------------------------------------- reglas por instruccion
    def regs(self, x):
        u = 0
        for t in re.findall(r'[a-z][a-z0-9]*', x):
            if t in D.REG: u |= ALL(D.REG[t][0])
        return u

    def addr(self, s):
        """registros de la direccion de un operando de memoria: solo la mitad baja"""
        m = re.search(r'\[([^\]]*)\]', s); u = 0
        if m:
            for t in re.findall(r'[a-z][a-z0-9]*', m.group(1)):
                if t in D.REG: u |= LO(D.REG[t][0])
        return u

    def ind(self, a):
        nm = self.g.imports.get(self.g.ins[a][2])
        return ('imp', self.g.impname(nm)) if nm else ('ind',)

    def gp(self, a, x):
        return ALL('rax') if self.pasa_rax(self.cur, a) else 0

    def guardas(self):
        """__guard_dispatch_icall (`jmp rax`) lleva el destino en rax, fuera del ABI: ranuras de memoria que apuntan a el"""
        g = self.g; self.gfn = set()
        for f in self.flist:
            if g.ins[f][0] == 'jmp' and g.ins[f][1] == 'rax': self.gfn.add(f)
        for f in self.flist:
            m = re.match(r'^0x[0-9a-f]+$', g.ins[f][1]) if g.ins[f][0] == 'jmp' else None
            if m and int(m.group(0), 16) - g.pe.base in self.gfn: self.gfn.add(f)
        self.slots = {q for q in g.pe.relocs if g.pe.off(q) is not None and g.pe.u64(q) - g.pe.base in self.gfn}
        self.gdirect = {'0x%x' % (g.pe.base + f) for f in self.gfn}
        self.usa = {}

    def pasa_rax(self, f, a):
        """la llamada indirecta de a puede ir a un guarda: por una ranura global, o desde una funcion que lee la ranura
        (la carga en un registro y llama despues) o que recibe el puntero del guarda con lea"""
        g = self.g
        if '[rip' in g.ins[a][1] and g.ins[a][2] not in g.imports: return True
        return self.usa.get(f, False)

    def target(self, tg):
        """granos que necesita el destino directo tg"""
        g = self.g
        if not (tg in g.funcs and (tg in g.ins or tg in g.repl)): return ('ind',)
        return ('dir', tg)

    def rule(self, a, op, x, live):
        """(usa, define, [(si vivo, usa)], destino de llamada | None, cola)"""
        g = self.g
        if op in NOPS or op.startswith('rex'): return 0, 0, (), None, False
        ops = g.split(x)
        if op in ('ret', 'repz ret', 'rep ret'): return ALL('rax'), 0, (), None, False
        if op == 'call':
            if re.match(r'^0x[0-9a-f]+$', x): return 0, ALL('rax'), (), self.target(int(x, 16) - g.pe.base), False
            u = self.addr(x) if '[' in x else self.regs(x)
            return u | self.gp(a, x), ALL('rax'), (), self.ind(a), False
        if op == 'jmp':
            if re.match(r'^0x[0-9a-f]+$', x):
                tg = int(x, 16) - g.pe.base
                return (0, 0, (), None, False) if g.inrange(g.rng, tg) else (0, 0, (), self.target(tg), True)
            if a in self.jt: return self.regs(x), 0, (), None, False
            return (self.addr(x) if '[' in x else self.regs(x)) | self.gp(a, x), 0, (), self.ind(a), True
        if op.startswith('j') and op[1:] in D.CC:
            tg = int(x, 16) - g.pe.base
            return (0, 0, (), None, False) if g.inrange(g.rng, tg) else (0, 0, (), self.target(tg), True)
        base = op.split()[-1]
        mem = 0
        for o in ops:
            if '[' in o: mem |= self.addr(o)
        try: O = [g.operand(o, a) for o in ops]
        except Exception: return self.regs(x), 0, (), None, False
        d = O[0] if O else None; s = O[1] if len(O) > 1 else None
        rd = d is not None and d.k == 'r'
        n = (d.n or (s.n if s is not None else None)) if d is not None else None
        def src(o, w): return W(o.r, w, o.hi) if o.k == 'r' else 0
        if op in ('mov', 'movabs'):
            if not rd: return mem | src(s, n), 0, (), None, False
            if d.r == 'rsp': return mem | src(s, 64) | RSP, 0, (), None, False
            return self.copy(d, s, mem, n)
        if op in ('movzx', 'movsx', 'movsxd') and rd:
            sn = s.n or 8
            if d.n >= 32: return mem, ALL(d.r), ((ALL(d.r), src(s, sn)),), None, False
            return mem | src(s, sn), 0, (), None, False
        if op == 'lea' and rd and d.n >= 32 and d.r != 'rsp':
            rs = [D.REG[t] for t in re.findall(r'[a-z][a-z0-9]*', ops[1]) if t in D.REG]
            lo = hi = 0
            for r, w, _ in rs:
                lo |= LO(r)
                hi |= ALL(r) if w == 64 and r != 'rsp' else LO(r)
            fl = [(LO(d.r), lo)]
            if d.n == 64: fl.append((H(d.r), hi))
            return 0, ALL(d.r), tuple(fl), None, False
        if rd and s is not None and s.k == 'r' and d.r == s.r and d.n == s.n and len(ops) == 2:
            if op == 'xchg' and d.n in (8, 16, 64): return 0, 0, (), None, False          # nop de 2 bytes
            if op in ('xor', 'sub', 'sbb') and d.n >= 32: return 0, ALL(d.r), (), None, False   # no depende del valor
            if op in ('xor', 'sub', 'sbb') and d.n == 8 and not d.hi and not s.hi: return 0, B(d.r), (), None, False
        if op == 'or' and rd and s.k == 'i' and d.n == 32 and s.v & 0xffffffff == 0xffffffff: return 0, ALL(d.r), (), None, False
        if op in ('cmp', 'test'):
            if not live: return 0, 0, (), None, False
            return mem | src(d, n) | src(s, n), 0, (), None, False
        if base in ('add', 'sub', 'and', 'or', 'xor', 'adc', 'sbb', 'inc', 'dec', 'neg', 'not', 'imul') and op == base and not (op == 'imul' and len(ops) == 1):
            if not rd: return mem | (src(s, n) if s is not None else 0), 0, (), None, False
            if d.r == 'rsp': return RSP | mem | (src(s, 64) if s is not None else 0), 0, (), None, False
            srcs = [d] + O[1:] if len(ops) < 3 else O[1:]
            def rd_(w): 
                u = 0
                for o in srcs: u |= src(o, w)
                return u
            if n == 64:
                if live: return mem | rd_(64), ALL(d.r), (), None, False
                return mem, ALL(d.r), ((LO(d.r), rd_(32)), (H(d.r), rd_(64))), None, False
            if n == 32:
                if live: return mem | rd_(32), ALL(d.r), (), None, False
                return mem, ALL(d.r), ((ALL(d.r), rd_(32)),), None, False
            return mem | rd_(n), 0, (), None, False
        if op in ('shl', 'sal', 'shr', 'sar', 'rol', 'ror'):
            cl = B('rcx') if s is not None and s.k == 'r' else 0
            if not rd: return mem | cl, 0, (), None, False
            if n == 32: return cl | (LO(d.r) if live else 0), ALL(d.r), ((ALL(d.r), LO(d.r)),), None, False
            if n == 64:
                if op in ('shl', 'sal') and not live: return cl, ALL(d.r), ((LO(d.r), LO(d.r)), (H(d.r), ALL(d.r))), None, False
                return cl | (ALL(d.r) if live else 0), ALL(d.r), ((ALL(d.r), ALL(d.r)),), None, False
            return cl | W(d.r, n, d.hi), 0, (), None, False
        if op in CMOVS and rd:
            if n == 32: return mem, ALL(d.r), ((ALL(d.r), LO(d.r) | src(s, 32)),), None, False
            if n == 64: return mem, ALL(d.r), ((LO(d.r), LO(d.r) | src(s, 32)), (H(d.r), H(d.r) | (H(s.r) if s.k == 'r' else 0))), None, False
            return mem | src(s, n), 0, (), None, False
        if op in SETS:
            if rd and not d.hi: return 0, B(d.r), (), None, False
            return mem, 0, (), None, False
        if op == 'cdqe': return 0, ALL('rax'), ((ALL('rax'), LO('rax')),), None, False
        if op == 'cdq': return 0, ALL('rdx'), ((ALL('rdx'), LO('rax')),), None, False
        if op == 'cqo': return 0, ALL('rdx'), ((ALL('rdx'), ALL('rax')),), None, False
        if op == 'push': return mem | RSP | src(d, 64), 0, (), None, False
        if op == 'pop' and rd and d.r != 'rsp': return RSP, ALL(d.r), (), None, False
        if op == 'leave': return LO('rbp') | RSP, ALL('rbp'), (), None, False
        if op in ('mul', 'div', 'idiv') and n in (32, 64):
            u = mem | W('rax', n) | (0 if op == 'mul' else W('rdx', n)) | src(d, n)
            return u, ALL('rax') | ALL('rdx'), (), None, False
        if op in ('bsf', 'bsr', 'tzcnt', 'lzcnt', 'popcnt') and rd and n >= 32:     # con fuente 0 el destino es indefinido
            return mem | src(s, n), ALL(d.r), (), None, False
        if op == 'rdtsc': return 0, ALL('rax') | ALL('rdx'), (), None, False
        if any(o.k == 'x' for o in O):      # SSE: registros generales solo como direccion, fuente o destino
            u = mem; k = 0
            for i, o in enumerate(O):
                if o.k == 'r':
                    if i == 0 and o.n >= 32 and op in ('movd', 'movq', 'cvttss2si', 'cvttsd2si', 'cvtss2si', 'cvtsd2si', 'pmovmskb', 'movmskps', 'movmskpd', 'pextrw', 'pextrd'): k |= ALL(o.r)
                    else: u |= ALL(o.r)
            return u, k, (), None, False
        if op in ('cvttss2si', 'cvttsd2si', 'cvtss2si', 'cvtsd2si') and rd and d.n >= 32: return mem, ALL(d.r), (), None, False
        u = self.regs(x)
        for r in IMPL.get(base, ()): u |= ALL(r)
        return u, 0, (), None, False

    def xrule(self, op, x, live):
        u, k, fl, wr = self.xrule_(op, x, live)
        m = re.match(r'^[xy]mm(\d+)', x)
        if m and int(m.group(1)) > 5:       # destino xmm6-15: su vida no se sigue aqui, asi que todo lo que lee cuenta
            for c, w in fl: u |= w
            fl = ()
        return u, k, fl, wr

    def xrule_(self, op, x, live):
        """lo mismo que rule() para xmm0-5: (usa, define, [(si vivo, usa)], escribe)"""
        g = self.g; ops = g.split(x)
        X = [int(o[3:]) if re.match(r'^[xy]mm\d+$', o) else None for o in ops]
        if not any(i is not None and i < 6 for i in X): return 0, 0, (), 0
        full = 0
        for i in X:
            if i is not None: full |= XM(i)
        d = X[0]; s = X[1] if len(X) > 1 else None
        def S(w): return XM(s, w) if s is not None else 0
        if d is None: # destino en memoria o registro general
            w = {'movss': 1, 'movd': 1, 'movsd': 3, 'movq': 3, 'cvttss2si': 1, 'cvtss2si': 1, 'cvttsd2si': 3, 'cvtsd2si': 3, 'movlpd': 3, 'movlps': 3,
                 'movhpd': 4, 'movhps': 4}.get(op, 7)
            if op == 'movd' and ops[0] in D.REG and D.REG[ops[0]][1] == 64: w = 3
            return S(w), 0, (), 0
        D_ = lambda w: XM(d, w)
        a = D_(7)
        if op in ('comiss', 'ucomiss', 'comisd', 'ucomisd'):
            if not live: return 0, 0, (), 0
            w = 1 if op.endswith('ss') else 3
            return D_(w) | S(w), 0, (), 0
        if op in SRC1: return 0, a, tuple((D_(w), S(w)) for w in (1, 2, 4)), a
        if op in ('movss', 'movsd'):
            if s is None: return 0, a, (), a
            if op == 'movss': return 0, D_(1), ((D_(1), S(1)),), a
            return 0, D_(3), ((D_(1), S(1)), (D_(2), S(2))), a
        if op in ('movd', 'movq'): return 0, a, ((D_(1), S(1)), (D_(2), S(2))), a
        if op in ('xorps', 'xorpd', 'pxor', 'pcmpeqd', 'pcmpeqb', 'pcmpeqw', 'psubd', 'psubq', 'psubw', 'psubb') and s == d: return 0, a, (), a
        if op in ('andps', 'andpd', 'pand', 'orps', 'orpd', 'por', 'xorps', 'xorpd', 'pxor', 'andnps', 'andnpd', 'pandn'):
            return 0, a, tuple((D_(w), D_(w) | S(w)) for w in (1, 2, 4)), a
        if op in ('addss', 'subss', 'mulss', 'divss', 'minss', 'maxss') or (op.startswith('cmp') and op.endswith('ss')): return 0, D_(1), ((D_(1), D_(1) | S(1)),), a
        if op in ('addsd', 'subsd', 'mulsd', 'divsd', 'minsd', 'maxsd') or (op.startswith('cmp') and op.endswith('sd')): return 0, D_(3), ((D_(3), D_(3) | S(3)),), a
        if op in ('cvtsi2ss',): return 0, D_(1), (), a
        if op in ('cvtsi2sd',): return 0, D_(3), (), a
        if op in ('sqrtss', 'roundss'): return 0, D_(1), ((D_(1), S(1)),), a
        if op in ('sqrtsd', 'roundsd'): return 0, D_(3), ((D_(3), S(3)),), a
        if op == 'cvtss2sd': return 0, D_(3), ((D_(3), S(1)),), a
        if op == 'cvtsd2ss': return 0, D_(1), ((D_(1), S(3)),), a
        if op in ('movlpd', 'movlps'): return 0, D_(3), (), a
        if op in ('movhpd', 'movhps'): return 0, D_(4), (), a
        if op == 'movlhps': return 0, D_(4), ((D_(4), S(3)),), a
        if op == 'movhlps': return 0, D_(3), ((D_(3), S(4)),), a
        if op in ('punpcklqdq', 'unpcklpd'): return 0, a, ((D_(1), D_(1)), (D_(2), D_(2)), (D_(4), S(3))), a
        if op in ('unpcklps', 'punpckldq'): return 0, a, ((D_(1), D_(1)), (D_(2), S(1)), (D_(4), D_(2) | S(2))), a
        if op in ('cvtps2pd', 'cvtdq2pd'): return 0, a, ((D_(3), S(1)), (D_(4), S(2))), a
        if op in ('pslldq', 'psrldq', 'psllq', 'psrlq', 'pslld', 'psrld', 'psllw', 'psrlw', 'psraw', 'psrad'): return 0, a, ((a, a | S(7)),), a
        if op in UNARIAS: return 0, a, ((a, S(7)),), a
        if op.startswith(('padd', 'psub', 'pmul', 'pcmp', 'punpck', 'unpck', 'pack', 'pmin', 'pmax', 'pavg', 'pmadd', 'shuf', 'pshufb', 'blend', 'pblend', 'palignr', 'psad')) \
                or op in ('addps', 'subps', 'mulps', 'divps', 'minps', 'maxps', 'addpd', 'subpd', 'mulpd', 'divpd', 'minpd', 'maxpd', 'haddps'):
            return 0, a, ((a, a | S(7)),), a
        return full, 0, (), a

    def copy(self, d, s, mem, n):
        r = d.r
        if s.k != 'r' or s.r == 'rsp':
            sb = sl = sh = RSP if s.k == 'r' else 0
        elif s.hi: sb = sl = sh = L(s.r)
        else: sb, sl, sh = B(s.r), L(s.r), H(s.r)
        if n == 64: return mem, ALL(r), ((B(r), sb), (L(r), sl), (H(r), sh)), None, False
        if n == 32: return mem, ALL(r), ((B(r), sb), (L(r), sl)), None, False
        if n == 16: return mem, B(r), ((B(r), sb), (L(r), sl)), None, False
        if d.hi: return mem, 0, ((L(r), sb),), None, False
        return mem, B(r), ((B(r), sb),), None, False

    # ---------------------------------------------------------------- guardados del valor de entrada
    def entry_saves(self, f, seen):
        g = self.g; info = {}
        for a in seen:
            op, x, t = g.ins[a]; wr = set(); sv = None
            ops = g.split(x) if x else []
            m = None
            if op == 'push' and x in CALLEE: sv = x
            elif op == 'mov' and len(ops) == 2 and ops[1] in CALLEE and re.match(r'^QWORD PTR \[(rsp|rbp|rax|r11)[+-]', ops[0]): sv = ops[1]
            elif op == 'mov' and len(ops) == 2 and ops[1] in ('r10', 'r11') and re.match(r'^QWORD PTR \[rsp(\+0x8)?\]$', ops[0]): sv = ops[1]   # __chkstk
            elif op in ('movaps', 'movups', 'movapd', 'movdqa', 'movdqu') and len(ops) == 2 and re.match(r'^xmm([6-9]|1[0-5])$', ops[1]) \
                    and re.match(r'^XMMWORD PTR \[(rsp|rbp|rax|r11)([+-]|\])', ops[0]): sv = ops[1]
            if sv is None:
                for i, o in enumerate(ops):
                    if '[' in o: continue
                    if o in D.REG and D.REG[o][0] in CALLEE + ('r10', 'r11'): wr.add(D.REG[o][0])
                    elif o.startswith(('xmm', 'ymm')): wr.add('xmm' + o[3:])
                base = op.split()[-1] if op else ''
                for r in IMPL.get(base, ()): wr.add(r)
                if op == 'leave': wr.add('rbp')
                if op == 'call': wr |= {'r10', 'r11'}
            info[a] = (sv, wr)
        may = {f: set()}; work = [f]
        while work:
            a = work.pop()
            if a not in seen: continue
            o = may[a] | info[a][1]
            for s in seen[a]:
                if s is None: continue
                if s not in may: may[s] = set(o); work.append(s)
                elif not o <= may[s]: may[s] |= o; work.append(s)
        return {a for a, (sv, wr) in info.items() if sv and a in may and sv not in may[a]}

    # ---------------------------------------------------------------- una funcion
    def prepare(self, f, seen, jt, live):
        g = self.g; self.jt = jt; self.cur = f
        self.usa[f] = any(g.ins[a][2] in self.slots or g.ins[a][2] in self.gfn for a in seen)
        F = Fn(); F.skip = self.entry_saves(f, seen)
        F.order = sorted(seen, reverse=True); F.ins = {}; F.succ = seen; F.calls = set(); F.wr = {}; F.xw = 0; F.xloc = True; F.xmv = {}; F.xin = 0
        for a in F.order:
            op, x, t = g.ins[a]
            if a in F.skip: r = (RSP | self.addr(x), 0, (), None, False)
            else: r = self.rule(a, op, x, live.get(a, ()))
            if 'mm' in x:
                q = self.xrule(op, x, live.get(a, ()))
                r = (r[0] | q[0], r[1] | q[1], tuple(r[2]) + tuple(q[2]), r[3], r[4])
                if q[3]: F.wr[a] = q[3]; F.xw |= q[3]
            F.ins[a] = r
            if r[3] and r[3][0] == 'dir': F.calls.add(r[3][1])
            for s in seen[a]:
                if s is not None and s not in seen and s in g.funcs: F.calls.add(s); F.xloc = False
        # registros de argumento que escribe cada instruccion (para saber cuales quedan indefinidos tras una llamada)
        F.mod = 0; F.und = {}
        for a in F.order:
            op, x, t = g.ins[a]; w = 0
            for o in (g.split(x) if x else ()):
                if o in D.REG and D.REG[o][0] in CLOB: w |= ALL(D.REG[o][0])
            for r in IMPL.get(op.split()[-1] if op else '', ()):
                if r in CLOB: w |= ALL(r)
            if op in ('cdq', 'cqo', 'rdtsc'): w |= ALL('rdx')
            if w: F.wr[a] = F.wr.get(a, 0) | w
            r = F.ins[a]
            for q in CLOB:
                if r[1] & ALL(q) == ALL(q): F.mod |= ALL(q)
            if r[3] and r[3][0] != 'dir': F.mod |= CLOBM
        self.fn[f] = F

    def need(self, tgt):
        if tgt[0] == 'ind': return GENERIC | XARGS
        if tgt[0] == 'imp': return self.arity.get(tgt[1], GENERIC)
        f = tgt[1]; g = self.g
        if f in g.repl:
            n = g.repl[f]
            return (self.arity[n] if n in self.arity else GENERIC | XARGS) | (self.inb.get(f, 0) & ALLVOL)
        if f in g.hooks: return GENERIC | (self.inb.get(f, 0) & (ALLVOL | XMASK))
        return self.inb.get(f, 0)

    def xmods(self, tgt):
        """xmm0-5 que puede dejar cambiados el destino de una llamada"""
        return XMASK if tgt[0] != 'dir' else self.xmod.get(tgt[1], XMASK)

    def undefined(self, f):
        """argumentos con basura segura en cada llamada: los que estropeo una llamada anterior en todos los caminos.
        (El compilador puede contar con que una funcion conocida NO toca un registro: solo cuentan los que toca de verdad.)"""
        F = self.fn[f]; g = self.g
        if not any(F.ins[a][3] for a in F.order): return
        inn = {f: 0}; work = [f]
        while work:
            a = work.pop()
            o = inn[a] & ~F.wr.get(a, 0); tg = F.ins[a][3]
            if tg and not F.ins[a][4]: o |= (CLOBM if tg[0] != 'dir' else self.mod.get(tg[1], 0)) | (self.xmods(tg) & ~XM(0))
            for s in F.succ[a]:
                if s not in F.succ: continue
                n = o if s not in inn else inn[s] & o
                if inn.get(s) != n: inn[s] = n; work.append(s)
        F.und = {a: m for a, m in inn.items() if m and F.ins[a][3]}

    def homed(self, f):
        """xmm cuyo valor actual ya esta en el estado del hilo (no hay que guardarlo antes de llamar o volver)"""
        F = self.fn[f]
        if not F.xloc: return {}
        inn = {f: XMASK}; work = [f]
        while work:
            a = work.pop()
            o = inn[a] & ~F.wr.get(a, 0); tg = F.ins[a][3]
            if tg and not F.ins[a][4]:
                m = self.xmods(tg); o = (o & ~m) | (m & XM(0))
            for s in F.succ[a]:
                if s not in F.succ: continue
                n = o if s not in inn else inn[s] & o
                if inn.get(s) != n: inn[s] = n; work.append(s)
        return inn

    def xpre(self, f, a, home):
        """partes de xmm0-5 que hay que dejar en el estado del hilo antes de la llamada o el ret de a"""
        F = self.fn[f]; r = F.ins[a]; m = 0
        if r[3]:
            m = self.need(r[3]) & XMASK
            if r[4] and not self.xmods(r[3]) & XM(0) and self.xmod.get(f, 0) & XM(0): m |= self.retd.get(f, 0)
        elif self.g.ins[a][0].endswith('ret') and self.xmod.get(f, 0) & XM(0): m = self.retd.get(f, 0)
        return m & ~F.und.get(a, 0) & ~home.get(a, 0)

    def solve(self, f, modo, home=None):
        """modo 0: lo que necesita al entrar. 1: igual, sin contar lo que solo se devuelve (rax, xmm0).
        2: xmm que usan de verdad las variables locales (con lo que hay que copiar en llamadas y ret)."""
        F = self.fn[f]; inn = self.warm.setdefault((f, modo), {}); g = self.g; order = F.order; ins = F.ins; succ = F.succ
        ch = True
        while ch:
            ch = False
            for a in order:
                o = 0
                for s in succ[a]:
                    if s in inn: o |= inn[s]
                    elif s is not None and s not in succ:
                        o |= self.need(self.target(s)) if s in g.funcs else 0
                u, k, fl, tg, tail = ins[a]
                ret = tg is None and g.ins[a][0].endswith('ret')
                if ret: u = 0 if modo == 1 else u | (XM(0) if modo == 0 else 0)
                if tg and not tail: k |= self.xmods(tg) & XM(0)
                v = u | (o & ~k)
                for c, w in fl:
                    if o & c: v |= w
                if modo == 2:
                    if tg or ret: v |= self.xpre(f, a, home)
                elif tg: v |= self.need(tg) & ~F.und.get(a, 0)
                if inn.get(a) != v: inn[a] = v; ch = True
        return inn.get(f, 0)

    def xplan(self):
        """tras need(): que copiar entre xmm locales y estado del hilo. retd = partes de xmm0 que alguien lee tras llamar a f"""
        g = self.g; self.retd = {}; called = set()
        for F in self.fn.values(): called |= F.calls
        for f in self.fn:
            if f in self.pointed or f not in called: self.retd[f] = XM(0)
        home = {f: self.homed(f) for f in self.fn}
        work = list(self.fn); inq = set(work); live = {}
        while work:
            f = work.pop(); inq.discard(f); F = self.fn[f]
            self.solve(f, 2, home[f]); inn = self.warm[(f, 2)]
            for a in F.order:
                tg = F.ins[a][3]
                ext = [s for s in F.succ[a] if s is not None and s not in F.succ and s in g.funcs]
                for s in ext: self.pide(s, XM(0), work, inq)
                if not tg or tg[0] != 'dir': continue
                if F.ins[a][4]: m = self.retd.get(f, 0)
                else:
                    m = 0
                    for s in F.succ[a]: m |= inn.get(s, 0)
                self.pide(tg[1], m & XM(0), work, inq)
        for f, F in self.fn.items():
            if not F.xloc: continue
            inn = self.warm[(f, 2)]; F.xin = inn.get(f, 0) & XMASK
            for a in F.order:
                tg = F.ins[a][3]
                if not tg and not g.ins[a][0].endswith('ret'): continue
                pre = self.xpre(f, a, home[f]); post = 0
                if tg and not F.ins[a][4] and self.xmods(tg) & XM(0):
                    for s in F.succ[a]: post |= inn.get(s, 0)
                    post &= XM(0)
                if pre or post: F.xmv[a] = (pre, post)

    def pide(self, f, m, work, inq):
        if f in self.fn and m & ~self.retd.get(f, 0):
            self.retd[f] = self.retd.get(f, 0) | m
            if f not in inq: inq.add(f); work.append(f)

    def xin(self, f): return self.fn[f].xin

    def run(self):
        callers = {}; self.warm = {}
        for f, F in self.fn.items():
            for c in F.calls: callers.setdefault(c, set()).add(f)
        # primero las llamadas y despues quien llama (postorden): casi todo converge a la primera
        pos = {}; fin = 0
        for r in self.fn:
            if r in pos: continue
            pos[r] = -1; st = [(r, iter(sorted(self.fn[r].calls)))]
            while st:
                f, it = st[-1]
                for c in it:
                    if c in self.fn and c not in pos:
                        pos[c] = -1; st.append((c, iter(sorted(self.fn[c].calls)))); break
                else: pos[f] = fin; fin += 1; st.pop()
        # que registros estropea cada funcion (con lo que llama)
        g = self.g
        self.mod = {f: F.mod for f, F in self.fn.items() if f not in g.repl and f not in g.hooks}
        ch = True
        while ch:
            ch = False
            for f in sorted(self.mod, key=pos.get):
                m = self.mod[f]
                for c in self.fn[f].calls: m |= self.mod.get(c, 0)
                if m != self.mod[f]: self.mod[f] = m; ch = True
        self.xmod = {f: F.xw | (XMASK if any(r[3] and r[3][0] != 'dir' for r in F.ins.values()) else 0) for f, F in self.fn.items()}
        ch = True
        while ch:
            ch = False
            for f in sorted(self.xmod, key=pos.get):
                m = self.xmod[f]
                for c in self.fn[f].calls: m |= self.xmod.get(c, XMASK)
                if m != self.xmod[f]: self.xmod[f] = m; ch = True
        for f in self.fn: self.undefined(f)
        work = [(pos[f], f) for f in self.fn]
        if work:
            heapq.heapify(work); inq = {f for p, f in work}
            while work:
                p, f = heapq.heappop(work); inq.discard(f)
                v = self.solve(f, 0); R = ALL('rax') | XM(0)
                if v & R:      # rax y xmm0 al entrar: solo cuentan si se usan para algo mas que devolverlos
                    v = (v & ~R) | (self.solve(f, 1) & R)
                v &= GENERIC | ALLVOL | XMASK
                if v & ~self.inb.get(f, 0):
                    self.inb[f] = self.inb.get(f, 0) | v
                    for c in callers.get(f, ()):
                        if c not in inq: inq.add(c); heapq.heappush(work, (pos[c], c))
        self.xplan()

    # ---------------------------------------------------------------- firmas
    def sig(self, f):
        """[(registro, 32|64)] en el orden de paso (los de 32 bits primero: caben mas en r0-r3)"""
        v = self.inb.get(f, 0)
        a32 = (['rsp'] if v & RSP else []) + [r for r in ARGS if v & ALL(r) and not v & H(r)]
        return [(r, 32) for r in a32] + [(r, 64) for r in ARGS if v & H(r)]


def native_arity(rundir):
    """granos que lee cada IMP()/SDLN() de la capa nativa: los parametros que nombra su cuerpo"""
    import glob, os
    r = {}
    for fn in glob.glob(os.path.join(rundir, '*.c')):
        s = open(fn, encoding='utf-8').read()
        for m in re.finditer(r'^(IMP|SDLN)\((\w+)\)\s*\{', s, re.M):
            i = m.end(); d = 1
            while d and i < len(s):
                d += {'{': 1, '}': -1}.get(s[i], 0); i += 1
            body = s[m.end():i]; u = 0
            for a in ARGS:
                if re.search(r'\b%s\b' % a, body): u |= ALL(a)
            if re.search(r'\b(sp|rsp|ARG|A\d)\b', body): u |= RSP
            r[('imp_' if m.group(1) == 'IMP' else 'SDLN_') + m.group(2)] = u
    return r
