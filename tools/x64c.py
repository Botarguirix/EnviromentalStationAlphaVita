"""Traductor estatico x86-64 (PE de Windows, MSVC) -> C, para la PS Vita (ARMv7, 32 bits).

Uso: x64c.py EXE DESENSAMBLADO FUNCS.tsv SALIDA_DIR [muestra]
Todo lo que genera deriva del juego: solo en work/ (o ~/esa), nunca en el repositorio.

Modelo (docs/TRADUCTOR.md):
- La imagen del juego se carga en g_image[] (.bss del eboot). Una direccion de la imagen vale
  g_image + rva: el puntero del juego es un puntero de la Vita de 32 bits extendido a 64.
  Las direcciones se calculan en 32 bits (truncar la suma = sumar truncado, modulo 2^32).
- ABI Win64: rcx, rdx, r8, r9 y rsp entran como parametros; vuelve rax. rbx, rbp, rsi, rdi,
  r12-r15 y xmm6-15 los conserva quien es llamado: son locales. xmm0-5 son globales (g_x).
  rax, r10 y r11 se pasan por globales solo a las funciones que los leen al entrar (__chkstk...).
- Flags: locales; solo se calculan los que algun camino lee (analisis de vida por flag).
- Llamadas indirectas y vtables: dispatch(); importaciones de Windows: imp_<DLL>_<funcion>().
"""
import collections, gc, os, re, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from x64pe import PE, parse_dis

from x64c_defs import R64, REG, SZ, U, S, MASK, CC
import x64opt
FL = ('zf', 'sf', 'cf', 'of', 'pf')
VOLIN = ('rax', 'r10', 'r11')       # volatiles que alguna funcion lee al entrar
CALLEE = ('rbx', 'rbp', 'rsi', 'rdi', 'r12', 'r13', 'r14', 'r15')


def num(s):
    s = s.strip()
    neg = s.startswith('-')
    if neg: s = s[1:]
    v = int(s, 16) if s.startswith('0x') else int(s)
    return -v if neg else v


class Unimpl(Exception):
    pass


class Op:
    """operando: kind r (registro gp), x (xmm), m (memoria), i (inmediato)"""
    __slots__ = ('k', 'r', 'n', 'hi', 'addr', 'v', 'seg', 'ripv')

    def __repr__(self): return '%s:%s' % (self.k, self.r or self.addr or self.v)


class Gen:
    def __init__(self, pe, ins, order, funcs):
        self.pe, self.ins, self.order = pe, ins, order
        self.imports = pe.imports()
        self.funcs = funcs            # rva -> tipo
        self.starts = sorted(funcs)
        self.region = {}              # raiz -> [(b, e)]
        frag = collections.defaultdict(list)
        for b, e, u in pe.pdata:
            root = pe.parent.get(b, b)
            frag[root].append((b, e))
        self.pdroot = frag
        self.volin = {}               # funcion -> volatiles que lee al entrar
        self.idx = {a: i for i, a in enumerate(order)}
        self.nxt = {}
        for i, a in enumerate(order[:-1]): self.nxt[a] = order[i + 1]
        self.stats = collections.Counter()
        self.unimpl = collections.Counter()
        self.repl = {}                # rva -> funcion nativa que sustituye a la traducida
        self.memo = {}                # rva -> (explore..., liveness): no repetir analisis
        self.und = 0                  # argumentos indefinidos en la instruccion actual (x64opt)
        self.opt = None               # x64opt.Opt: firmas propias (G_<rva>); None = todo generico
        self.hooks = {}               # rva -> funcion nativa que envuelve a la traducida (F_<rva>_orig)

    # ------------------------------------------------------------------ operandos
    def operand(self, s, a):
        s = s.strip(); o = Op(); o.r = o.addr = o.v = o.seg = o.ripv = None; o.hi = 0
        if s in REG:
            o.k = 'r'; o.r, o.n, o.hi = REG[s]; return o
        m = re.match(r'^[xy]mm(\d+)$', s)
        if m:
            o.k = 'x'; o.r = int(m.group(1)); o.n = 128; return o
        if re.match(r'^-?(0x[0-9a-f]+|\d+)$', s):
            o.k = 'i'; o.v = num(s); o.n = None; return o
        m = re.match(r'^(?:(BYTE|WORD|DWORD|QWORD|XMMWORD|TBYTE|YMMWORD|FWORD) PTR )?(?:([cdefgs]s):)?(.*)$', s)
        if not m: raise Unimpl('operando ' + s)
        o.k = 'm'; o.n = SZ.get(m.group(1)) if m.group(1) else None; o.seg = m.group(2)
        e = m.group(3)
        if not e.startswith('['):
            # direccion absoluta (ds:0x...), solo con segmento; gs:0x.. es el TEB
            if o.seg == 'gs': o.addr = 'GS(0x%xu)' % (num(e) & 0xffffffff); return o
            o.addr = self.absaddr(num(e), a); return o
        e = e[1:-1]
        if e.startswith('rip'):
            t = self.ins[a][2]
            if t is None: raise Unimpl('rip sin destino')
            o.addr = self.imga(t); o.ripv = t
            return o
        parts = re.findall(r'([+-]?)([^+-]+)', e)
        terms = []
        for sg, p in parts:
            if '*' in p:
                r, k = p.split('*'); rr = REG[r][0]
                if REG[r][1] not in (32, 64): raise Unimpl('indice 16')
                terms.append(('-' if sg == '-' else '+') + '(uint32_t)%s*%s' % (rr, k))
            elif p in REG:
                if REG[p][1] not in (32, 64): raise Unimpl('base 16 ' + p)
                terms.append(('-' if sg == '-' else '+') + '(uint32_t)' + REG[p][0])
            else:
                v = num(p)
                if sg == '-': v = -v
                terms.append('%+d' % v if abs(v) < 0x80000000 else ('+0x%xu' % (v & 0xffffffff)))
        ex = ''.join(terms).lstrip('+')
        o.addr = '(uint32_t)(%s)' % ex
        if o.seg == 'gs': o.addr = 'GS(%s)' % o.addr
        return o

    def imga(self, rva):
        return '(IMG+0x%xu)' % rva

    def absaddr(self, v, a):
        if self.pe.base <= v < self.pe.base + self.pe.imgsize:
            return self.imga(v - self.pe.base)
        return '0x%xu' % (v & 0xffffffff)

    def ld(self, o, n=None):
        """valor (sin signo, tipo de n bits) de un operando"""
        n = n or o.n
        if o.k == 'r':
            if o.r == 'rsp':
                return '(%s)rsp' % U[n]
            if o.hi: return '(uint8_t)(%s>>8)' % o.r
            return '(%s)%s' % (U[n], o.r) if n != 64 else o.r
        if o.k == 'i':
            return '(%s)0x%xull' % (U[n], o.v & ((1 << n) - 1)) if n == 64 else '(%s)0x%xu' % (U[n], o.v & ((1 << n) - 1))
        if o.k == 'm':
            if o.seg == 'gs' or o.seg == 'fs':
                return 'L%d(%s)' % (n, o.addr)
            return 'L%d(%s)' % (n, o.addr)
        if o.k == 'x':
            if n == 32: return 'X%d.d[0]' % o.r
            if n == 64: return 'X%d.q[0]' % o.r
        raise Unimpl('ld %r' % o)

    def st(self, o, v, n=None):
        n = n or o.n
        if o.k == 'r':
            if o.r == 'rsp':
                if n != 64: raise Unimpl('esp')
                return 'rsp=(uint32_t)(%s);' % v
            if n == 64: return '%s=%s;' % (o.r, v)
            if n == 32: return '%s=(uint32_t)(%s);' % (o.r, v)
            if n == 16: return '%s=(%s&~0xffffull)|(uint16_t)(%s);' % (o.r, o.r, v)
            if o.hi: return '%s=(%s&~0xff00ull)|((uint64_t)(uint8_t)(%s)<<8);' % (o.r, o.r, v)
            return '%s=(%s&~0xffull)|(uint8_t)(%s);' % (o.r, o.r, v)
        if o.k == 'm':
            return 'S%d(%s,%s);' % (n, o.addr, v)
        if o.k == 'x':
            if n == 32: return 'X%d.q[0]=(uint32_t)(%s);X%d.q[1]=0;' % (o.r, v, o.r)
            if n == 64: return 'X%d.q[0]=(%s);X%d.q[1]=0;' % (o.r, v, o.r)
        raise Unimpl('st %r' % o)

    def lea(self, s, n, a):
        """valor de lea en n bits (64 exacto: lea se usa para aritmetica)"""
        e = s.strip()[1:-1]
        if e.startswith('rip'):
            return '(uint64_t)' + self.imga(self.ins[a][2])
        parts = re.findall(r'([+-]?)([^+-]+)', e)
        terms = []
        T = U[64] if n == 64 else U[32]
        for sg, p in parts:
            if '*' in p:
                r, k = p.split('*')
                terms.append(sg + '(%s)%s%s*%s' % (T, '(uint32_t)' if REG[r][1] == 32 else '', REG[r][0], k))
            elif p in REG:
                if REG[p][1] == 32: terms.append(sg + '(%s)(uint32_t)%s' % (T, REG[p][0]))
                elif REG[p][1] == 64: terms.append(sg + '(%s)%s' % (T, REG[p][0]))
                else: raise Unimpl('lea16base')
            else:
                v = num(p); v = -v if sg == '-' else v
                terms.append(('+(%s)0x%xull' % (T, v & 0xffffffffffffffff)) if n == 64 else ('+0x%xu' % (v & 0xffffffff)))
        if not terms[0].startswith(('+', '-')): terms[0] = '+' + terms[0]
        return '(%s)(0%s)' % (T, ''.join(terms))

    # ------------------------------------------------------------------ flags
    def flags_arith(self, kind, n, a, b, r, live, out, cin=None):
        """kind: add/sub/logic/inc/dec/neg/adc/sbb"""
        sh = n - 1; Un = U[n]
        if 'zf' in live: out.append('zf=(%s)%s==0;' % (Un, r))
        if 'sf' in live: out.append('sf=(%s)%s>>%d;' % (Un, r, sh))
        if 'pf' in live: out.append('pf=PF(%s);' % r)
        if kind == 'logic':
            if 'cf' in live: out.append('cf=0;')
            if 'of' in live: out.append('of=0;')
        elif kind == 'add':
            if 'cf' in live: out.append('cf=(%s)%s<(%s)%s;' % (Un, r, Un, a))
            if 'of' in live: out.append('of=(%s)((~(%s^%s))&(%s^%s))>>%d;' % (Un, a, b, a, r, sh))
        elif kind == 'adc':
            if 'cf' in live: out.append('cf=%s?((%s)%s<=(%s)%s):((%s)%s<(%s)%s);' % (cin, Un, r, Un, a, Un, r, Un, a))
            if 'of' in live: out.append('of=(%s)((~(%s^%s))&(%s^%s))>>%d;' % (Un, a, b, a, r, sh))
        elif kind == 'sub':
            if 'cf' in live: out.append('cf=(%s)%s<(%s)%s;' % (Un, a, Un, b))
            if 'of' in live: out.append('of=(%s)((%s^%s)&(%s^%s))>>%d;' % (Un, a, b, a, r, sh))
        elif kind == 'sbb':
            if 'cf' in live: out.append('cf=%s?((%s)%s<=(%s)%s):((%s)%s<(%s)%s);' % (cin, Un, a, Un, b, Un, a, Un, b))
            if 'of' in live: out.append('of=(%s)((%s^%s)&(%s^%s))>>%d;' % (Un, a, b, a, r, sh))
        elif kind == 'inc':
            if 'of' in live: out.append('of=(%s)%s==(%s)1<<%d;' % (Un, r, Un, sh))
        elif kind == 'dec':
            if 'of' in live: out.append('of=(%s)%s==(%s)(((%s)1<<%d)-1);' % (Un, r, Un, Un, sh))
        elif kind == 'neg':
            if 'cf' in live: out.append('cf=(%s)%s!=0;' % (Un, a))
            if 'of' in live: out.append('of=(%s)%s==(%s)1<<%d;' % (Un, r, Un, sh))

    # ------------------------------------------------------------------ uso de flags y registros
    FLAG_DEF = {}

    def fuse(self, op):
        """(lee, escribe) flags de la instruccion"""
        allf = set(FL)
        if op.startswith('j') and op[1:] in CC: return self.ccflags(op[1:]), set()
        if op.startswith('set') and op[3:] in CC: return self.ccflags(op[3:]), set()
        if op.startswith('cmov') and op[4:] in CC: return self.ccflags(op[4:]), set()
        if op in ('add', 'sub', 'cmp', 'and', 'or', 'xor', 'test', 'neg', 'imul', 'mul', 'xadd', 'lock xadd',
                  'cmpxchg', 'lock cmpxchg', 'lock add', 'lock sub', 'lock and', 'lock or', 'lock xor',
                  'comiss', 'comisd', 'ucomiss', 'ucomisd', 'vcomisd', 'vucomisd', 'vcomiss', 'vucomiss',
                  'bsf', 'bsr', 'tzcnt', 'lzcnt', 'popcnt', 'div', 'idiv', 'sahf', 'popf', 'cmpxchg8b', 'lock cmpxchg8b', 'lock cmpxchg16b',
                  'scas', 'cmps', 'repz cmps', 'repnz scas', 'repz scas', 'repnz cmps', 'repe cmps'):
            r = {'sahf'} if False else set()
            return r, allf
        if op in ('inc', 'dec', 'lock inc', 'lock dec'): return set(), allf - {'cf'}
        if op in ('shl', 'shr', 'sar', 'sal', 'rol', 'ror', 'shld', 'shrd', 'rcl', 'rcr'):
            return set(allf) if op in ('rcl', 'rcr') else set(allf), allf   # cuenta 0 conserva flags
        if op in ('adc', 'sbb'): return {'cf'}, allf
        if op in ('bt', 'bts', 'btr', 'btc', 'lock bts', 'lock btr', 'lock btc'): return set(), {'cf'}
        if op in ('clc', 'stc'): return set(), {'cf'}
        if op == 'cmc': return {'cf'}, {'cf'}
        if op in ('lahf', 'pushf'): return allf, set()
        if op in ('call', 'ret'): return set(), allf
        return set(), set()

    def ccflags(self, cc):
        e = CC[cc]
        return set(f for f in FL if f in e)

    # ------------------------------------------------------------------ funciones
    def func_ranges(self, f):
        if f in self.pdroot: return sorted(self.pdroot[f])
        return None

    def inrange(self, rng, a):
        return any(b <= a < e for b, e in rng)

    def explore(self, f):
        return self.memo[f][:5] if f in self.memo else self.explore_(f)

    def explore_(self, f):
        """recorrido desde la entrada: instrucciones alcanzables, sucesores, tablas de switch"""
        rng = self.func_ranges(f)
        nextstart = None
        if rng is None:
            # hasta la siguiente funcion con .pdata: el codigo de hojas vecinas sin .pdata se comparte (saltos entre ellas)
            if not hasattr(self, 'pstarts'):
                self.pstarts = sorted(b for b, e, u in self.pe.pdata)
            import bisect
            i = bisect.bisect_right(self.pstarts, f)
            nextstart = self.pstarts[i] if i < len(self.pstarts) else f + 0x10000
            # una funcion sin .pdata no puede invadir la de .pdata siguiente
            rng = [(f, nextstart)]
        seen = {}; work = [f]; jt = {}; tails = set(); missing = set()
        while work:
            a = work.pop()
            while a not in seen:
                if not self.inrange(rng, a):
                    tails.add(a); break
                if a not in self.ins:
                    missing.add(a); break
                op, x, t = self.ins[a]
                nx = self.nxt.get(a)
                succ = []
                stop = False
                if op == 'jmp' or op.startswith('j') and op[1:] in CC or op in ('jrcxz', 'jecxz', 'loop', 'loope', 'loopne'):
                    if re.match(r'^0x[0-9a-f]+$', x):
                        tg = int(x, 16) - self.pe.base
                        if self.inrange(rng, tg): succ.append(tg)
                        else: tails.add(tg)
                        if op == 'jmp': stop = True
                    else:
                        tbl = self.jumptable(a, f)
                        if tbl is not None:
                            jt[a] = tbl
                            for tg in tbl:
                                if self.inrange(rng, tg): succ.append(tg)
                        stop = True
                elif op in ('ret', 'int3', 'ud2', 'hlt', 'retf', 'iret', 'int', 'int1', 'udb', '(bad)', 'repz ret', 'rep ret') or op.startswith('rex'):
                    stop = True
                elif op == 'call' and self.noreturn(x):
                    stop = True
                seen[a] = succ + ([] if stop else [nx])
                for s in succ: work.append(s)
                if stop: break
                a = nx
                if a is None: break
        return seen, jt, tails, missing, rng

    NORET = None

    def noreturn(self, x):
        if self.NORET is None:
            self.NORET = set()
            for slot, nm in self.imports.items():
                if nm.split('!')[1] in ('ExitProcess', 'RaiseException', 'TerminateProcess', 'RaiseFailFastException', 'FatalExit'):
                    self.NORET.add(slot)
        m = re.match(r'^QWORD PTR \[rip\+0x[0-9a-f]+\]', x)
        return False

    def jumptable(self, a, f):
        """`jmp reg` precedido de `mov(sxd) reg2,DWORD PTR [base+idx*4+0xTBL]` (+ `add reg,base`): destinos"""
        i = self.idx[a]
        op, x, t = self.ins[a]
        for j in range(i - 1, max(i - 12, -1), -1):
            ob, xb, tb = self.ins[self.order[j]]
            m = re.match(r'^[re]?[a-z0-9]+,DWORD PTR \[(r[a-z0-9]+)\+(r[a-z0-9]+)\*4\+0x([0-9a-f]+)\]$', xb)
            if ob in ('mov', 'movsxd') and m:
                tbl = int(m.group(3), 16); idxr = m.group(2)
                n = None; t2 = None
                for k in range(j - 1, max(j - 12, -1), -1):
                    oc, xc, tc = self.ins[self.order[k]]
                    mm = re.match(r'^([re]?[a-z0-9]+),(0x[0-9a-f]+|\d+)$', xc)
                    if oc == 'cmp' and mm and REG.get(mm.group(1), (None,))[0] in (REG.get(idxr, (None,))[0], None) and n is None:
                        n = num(mm.group(2)) + 1
                    mb = re.match(r'^[re]?[a-z0-9]+,BYTE PTR \[(r[a-z0-9]+)\+(r[a-z0-9]+)\*1\+0x([0-9a-f]+)\]$', xc)
                    if oc == 'movzx' and mb and t2 is None:
                        t2 = int(mb.group(3), 16)
                    if oc.startswith('call') or oc == 'ret': break
                if n is None:
                    # sin cota (memset/memcpy de la CRT): leer mientras el destino caiga en la funcion
                    rng = self.func_ranges(f) or [(f, f + 0x10000)]
                    out = []
                    for q in range(512):
                        try: v = self.pe.u32(tbl + 4 * q)
                        except Exception: break
                        if not self.inrange(rng, v): break
                        out.append(v)
                    return sorted(set(out)) or None
                if t2 is not None:
                    try: cnt = max(self.pe.u8(t2 + q) for q in range(n)) + 1
                    except Exception: return None
                else: cnt = n
                if cnt > 4096: return None
                try: return sorted(set(self.pe.u32(tbl + 4 * q) for q in range(cnt)))
                except Exception: return None
        return None

    # ------------------------------------------------------------------ liveness
    def liveness(self, seen, f):
        """flags vivos tras cada instruccion; volatiles (rax,r10,r11) vivos a la entrada"""
        use = {}; dfn = {}
        for a in seen:
            op, x, t = self.ins[a]
            u, d = self.fuse(op)
            if op in ('shl', 'shr', 'sar', 'sal', 'rol', 'ror', 'shld', 'shrd'):
                # cuenta inmediata distinta de 0: escribe todo, no lee
                cnt = x.split(',')[-1]
                if re.match(r'^(0x[0-9a-f]+|\d+)$', cnt) and num(cnt) & 63: u = set()
            use[a], dfn[a] = u, d
        live_out = {a: set() for a in seen}
        live_in = {a: set() for a in seen}
        preds_order = sorted(seen, reverse=True)
        changed = True
        while changed:
            changed = False
            for a in preds_order:
                lo = set()
                for s in seen[a]:
                    if s in live_in: lo |= live_in[s]
                li = use[a] | (lo - dfn[a])
                if lo != live_out[a] or li != live_in[a]:
                    live_out[a], live_in[a] = lo, li; changed = True
        return live_out

    def volatile_in(self, seen, f):
        """rax/r10/r11 leidos antes de escribirse (camino desde la entrada; aproximacion por regex)"""
        res = set()
        work = [(f, frozenset())]; done = set()
        while work:
            a, wr = work.pop()
            key = (a, wr)
            if key in done or a not in seen: continue
            done.add(key)
            op, x, t = self.ins[a]
            toks = re.findall(r'[a-z0-9]+', x)
            regs = [REG[k][0] for k in toks if k in REG]
            dst = None
            ops = x.split(',')
            if op in ('mov', 'movzx', 'movsx', 'movsxd', 'lea', 'pop', 'movd', 'movq', 'cvttsd2si', 'cvttss2si', 'cvtsd2si', 'cvtss2si') or (op.startswith('set') and op[3:] in CC):
                d = ops[0].strip()
                if d in REG and (REG[d][1] >= 32): dst = REG[d][0]
                srcs = [REG[k][0] for k in re.findall(r'[a-z0-9]+', ','.join(ops[1:])) if k in REG]
                if d not in REG: srcs = regs
            elif op == 'xor' and len(ops) == 2 and ops[0] == ops[1] and ops[0] in REG and REG[ops[0]][1] >= 32:
                dst = REG[ops[0]][0]; srcs = []
            elif op in ('call',):
                srcs = regs
                if 'rax' in srcs: res.add('rax')
                continue        # tras una llamada, rax/r10/r11 quedan escritos
            else:
                srcs = regs
            for r in srcs:
                if r in VOLIN and r not in wr: res.add(r)
            nw = wr | ({dst} if dst in VOLIN else set())
            for s in seen[a]:
                if len(done) < 20000: work.append((s, frozenset(nw)))
        return res

    # ------------------------------------------------------------------ traduccion de una funcion
    def fname(self, rva): return self.repl.get(rva) or self.hooks.get(rva) or 'F_%x' % rva

    def translate(self, f):
        seen, jt, tails, missing, rng = self.explore(f)
        self.cur = f; self.rng = rng
        live = self.memo[f][5] if f in self.memo else self.liveness(seen, f)
        labels = set()
        for a, ss in seen.items():
            op = self.ins[a][0]
            for s in ss:
                if s != self.nxt.get(a) or op == 'jmp': labels.add(s)
            if op.startswith('j') or op.startswith('loop'):
                for s in ss: labels.add(s)
        for a, tbl in jt.items():
            for t in tbl: labels.add(t)
        body = []
        prev_fall = None
        un = 0
        addrs = sorted(seen)
        for k, a in enumerate(addrs):
            if prev_fall is not None and prev_fall != a:
                body.append('goto L_%x;' % prev_fall); labels.add(prev_fall)
            body.append(('@L', a))
            op, x, t = self.ins[a]
            self.und = self.opt.fn[f].und.get(a, 0) if self.opt else 0
            try:
                if self.opt and a in self.opt.fn[f].skip:   # guardado del valor de entrada: nadie lo lee
                    c = 'rsp-=8;' if op == 'push' else ';'; self.stats['guardados'] += 1
                else: c = self.instr(a, op, x, live.get(a, set()), jt)
                self.stats['ok'] += 1
            except Unimpl as e:
                self.unimpl[op + ' ' + str(e)[:40]] += 1
                self.stats['unimpl'] += 1
                un += 1
                c = 'TRAP(0x%x); /* %s %s */' % (a, op, x.replace('*/', ''))
            if self.own(f) and self.opt.fn[f].xloc:
                pre, post = self.opt.fn[f].xmv.get(a, (0, 0))
                c = self.xmov(pre, 'X', 'V') + re.sub(r'\bX([0-5])\b', r'V\1', c) + self.xmov(post, 'V', 'X')
            body.append(c)
            if op == 'call': body.append('FVUELVE(0x%x);' % f)   # perfilador: al volver, la muestra es de esta funcion
            succ = seen[a]
            fall = self.nxt.get(a)
            prev_fall = fall if (fall in succ and not op == 'jmp') else None
        for m in missing:
            body.append('L_%x: TRAP(0x%x); /* sin desensamblar */' % (m, m)); labels.add(m)
        if prev_fall is not None:
            body.append('goto L_%x;' % prev_fall)
        # etiquetas usadas que no estan en la funcion (caida fuera de la region): cola o trampa
        defined = set(seen) | set(missing)
        used = set(int(h, 16) for h in re.findall(r'goto L_([0-9a-f]+);', '\n'.join(b for b in body if isinstance(b, str))))
        for u in sorted(used - defined):
            body.append(('@L', u)); labels.add(u)
            self.und = 0; body.append(self.direct(u, tail=True) if u in self.funcs else 'TRAP(0x%x);' % u)
        out = []
        nm = ('F_%x_orig' % f) if f in self.hooks else self.fname(f)
        if self.own(f):
            loc = self.opt.fn[f].xloc
            sg = self.opt.sig(f); have = [r for r, n in sg]
            args = ','.join(r if n == 64 or r == 'rsp' else '(uint32_t)' + r for r, n in sg)
            out.append('uint64_t %s(uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, uint32_t rsp) { return G_%x(%s); }' % (nm, f, args))
            out.append('uint64_t G_%x(%s) {' % (f, ', '.join('uint64_t ' + r if n == 64 else 'uint32_t ' + (r if r == 'rsp' else r + '_') for r, n in sg) or 'void'))
            for r, n in sg:
                if n == 32 and r != 'rsp': out.append(' uint64_t %s=%s_;' % (r, r))
            miss = [r for r in ('rcx', 'rdx', 'r8', 'r9') if r not in have]
            if miss: out.append(' uint64_t %s;' % ', '.join(r + '=0' for r in miss))
            if 'rsp' not in have: out.append(' uint32_t rsp=0;')
        else:
            out.append('uint64_t %s(uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, uint32_t rsp) {' % nm)
        vi = self.volin.get(f, set())
        out.append(' uint64_t rax=%s, r10=%s, r11=%s, rbx=0, rbp=0, rsi=0, rdi=0, r12=0, r13=0, r14=0, r15=0;'
                   % tuple('g_' + r if r in vi else '0' for r in VOLIN))
        out.append(' uint8_t zf=0, sf=0, cf=0, of=0, pf=0, df=0; xmm_t X6, X7, X8, X9, X10, X11, X12, X13, X14, X15;')
        out.append(' FENTER(0x%x);' % f)
        if self.own(f) and loc: out.append(' xmm_t V0, V1, V2, V3, V4, V5; ' + self.xmov(self.opt.xin(f), 'V', 'X'))
        out.append(' (void)rax;(void)r10;(void)r11;(void)rbx;(void)rbp;(void)rsi;(void)rdi;(void)r12;(void)r13;(void)r14;(void)r15;(void)zf;(void)sf;(void)cf;(void)of;(void)pf;(void)df;')
        for b in body:
            if isinstance(b, tuple):
                if b[1] in labels: out.append('L_%x:;' % b[1])
            else:
                out.append(' ' + b)
        out.append('}')
        return '\n'.join(out), un, len(seen)

    # ------------------------------------------------------------------ llamadas
    def own(self, f):
        """la funcion se traduce con firma propia G_<rva> (ni nativa ni con gancho)"""
        return self.opt is not None and f in self.opt.fn and f not in self.repl and f not in self.hooks

    def gproto(self, f):
        return 'uint64_t G_%x(%s);' % (f, ','.join('uint%d_t' % n for r, n in self.opt.sig(f)) or 'void')

    @staticmethod
    def xmov(m, d, s):
        """copia entre los xmm0-5 locales (V) y los del hilo (X), solo las partes de la mascara"""
        c = ''
        for i in range(6):
            w = m >> x64opt.XB + 3 * i & 7
            f = '.v' if w & 4 else '.q[0]' if w & 2 else '.d[0]'
            if w: c += '%s%d%s=%s%d%s;' % (d, i, f, s, i, f)
        return c

    @staticmethod
    def impname(nm):
        return 'imp_' + re.sub(r'[^A-Za-z0-9_]', '_', nm.replace('.dll', '').replace('.DLL', '').replace('!', '_'))

    def cargs(self, need):
        """rcx..r9 de una llamada generica: 0 si el destino no lo lee o si aqui es basura (lo estropeo otra llamada)"""
        if not self.opt: return 'rcx,rdx,r8,r9'
        need &= ~self.und
        return ','.join(r if need & x64opt.ALL(r) else '0' for r in x64opt.ARGS)

    def calli(self, tgt, rsp, rax=False):
        if not self.opt: return 'rax=CALLI(%s,rcx,rdx,r8,r9,%s,rax,r10,r11);' % (tgt, rsp)
        return '%srax=CALLN(%s,%s,%s);' % ('g_rax=rax;' if rax else '', tgt, self.cargs(x64opt.GENERIC), rsp)

    def direct(self, tg, tail=False):
        rsp = 'rsp' if tail else 'rsp-8'
        if tg in self.funcs and (tg in self.ins or tg in self.repl):
            vi = self.volin.get(tg, set())
            pre = ''.join('g_%s=%s;' % (r, r) for r in VOLIN if r in vi)
            if self.own(tg):
                c = '%srax=G_%x(%s);' % (pre, tg, ','.join(rsp if r == 'rsp' else '0' if self.und & x64opt.ALL(r) else r if n == 64 else '(uint32_t)' + r for r, n in self.opt.sig(tg)))
            else: c = '%srax=%s(%s,%s);' % (pre, self.fname(tg), self.cargs(self.opt.need(('dir', tg)) if self.opt else 0), rsp)
        else:
            c = self.calli('(uint64_t)(IMG+0x%xu)' % tg, rsp)
            self.stats['call_unknown'] += 1
        if tail: c += 'return rax;'
        return c

    def calltarget(self, x, a, tail=False):
        rsp = 'rsp' if tail else 'rsp-8'
        if re.match(r'^0x[0-9a-f]+$', x):
            return self.direct(int(x, 16) - self.pe.base, tail)
        o = self.operand(x, a)
        if o.k == 'm' and getattr(o, 'ripv', None) in self.imports:
            nm = self.impname(self.imports[o.ripv])
            self.used_imports.add(nm[4:])
            c = 'rax=%s(%s,%s);' % (nm, self.cargs(self.opt.need(('imp', nm)) if self.opt else 0), rsp)
        else:
            c = self.calli(self.ld(o, 64), rsp, rax=self.opt is not None and self.opt.pasa_rax(self.cur, a))
        if tail: c += 'return rax;'
        return c

    # ------------------------------------------------------------------ instrucciones
    def instr(self, a, op, x, live, jt):
        ops = self.split(x)
        O = lambda i: self.operand(ops[i], a)
        nx = self.nxt.get(a)
        # --- saltos
        if op == 'jmp':
            if re.match(r'^0x[0-9a-f]+$', x):
                tg = int(x, 16) - self.pe.base
                if self.inrange(self.rng, tg): return 'goto L_%x;' % tg
                return self.direct(tg, tail=True)
            if a in jt:
                o = O(0)
                cases = ' '.join('case 0x%x: goto L_%x;' % (t, t) for t in jt[a] if self.inrange(self.rng, t))
                return 'switch((uint32_t)(%s)-IMG){%s default: TRAP(0x%x);}' % (self.ld(o, 64), cases, a)
            return self.calltarget(x, a, tail=True)
        if op.startswith('j') and op[1:] in CC:
            tg = int(x, 16) - self.pe.base
            if self.inrange(self.rng, tg): return 'if(%s) goto L_%x;' % (CC[op[1:]], tg)
            return 'if(%s){%s}' % (CC[op[1:]], self.direct(tg, tail=True))
        if op == 'call':
            return self.calltarget(x, a)
        if op in ('ret', 'repz ret', 'rep ret'):
            return 'return rax;'
        if op in ('int3', 'ud2', 'hlt', 'int', 'int1', '(bad)', 'udb') or op.startswith('rex'):
            return 'TRAP(0x%x);' % a
        if op in ('nop', 'pause', 'fwait', 'lfence', 'mfence', 'sfence', 'prefetchw', 'prefetchnta', 'prefetcht0', 'prefetcht1', 'prefetcht2', 'endbr64', 'vzeroupper'):
            return ';'
        if op == 'cld': return 'df=0;'
        if op == 'std': return 'df=1;'
        if op == 'clc': return 'cf=0;'
        if op == 'stc': return 'cf=1;'
        if op == 'cmc': return 'cf=!cf;'
        # --- movimientos
        if op == 'mov' or op == 'movabs':
            d, s = O(0), O(1)
            n = d.n or s.n
            if d.k == 'm' and d.n is None: d.n = n
            if d.k == 'r' and d.n == 64 and s.k == 'i' and op == 'mov':
                return self.st(d, '(uint64_t)(int64_t)(int32_t)0x%xu' % (s.v & 0xffffffff), 64) if s.v < 0x80000000 or s.v > 0xffffffff or s.v < 0 else self.st(d, '0x%xull' % s.v, 64)
            if s.k == 'i' and op == 'movabs' and (a in self.pe.relocs or any((a + q) in self.pe.relocs for q in range(1, 3))):
                v = s.v - self.pe.base
                if 0 <= v < self.pe.imgsize: return self.st(d, '(uint64_t)(IMG+0x%xu)' % v, 64)
            if s.k == 'i' and n == 64:
                return self.st(d, '0x%xull' % (s.v & 0xffffffffffffffff), 64)
            return self.st(d, self.ld(s, n), n)
        if op in ('movzx', 'movsx', 'movsxd'):
            d, s = O(0), O(1)
            sn = s.n or 8
            if op == 'movzx': v = '(%s)%s' % (U[d.n], self.ld(s, sn))
            else: v = '(%s)(%s)(%s)%s' % (U[d.n], S[d.n], S[sn], self.ld(s, sn))
            return self.st(d, v, d.n)
        if op == 'lea':
            d = O(0)
            return self.st(d, self.lea(ops[1], d.n if d.n == 64 else 32, a), d.n)
        if op in ('cdqe', 'cwde', 'cbw'):
            return {'cdqe': 'rax=(uint64_t)(int64_t)(int32_t)rax;', 'cwde': 'rax=(uint32_t)(int32_t)(int16_t)rax;',
                    'cbw': 'rax=(rax&~0xffffull)|(uint16_t)(int16_t)(int8_t)rax;'}[op]
        if op in ('cdq', 'cqo', 'cwd'):
            return {'cdq': 'rdx=(uint32_t)((int32_t)rax>>31);', 'cqo': 'rdx=(uint64_t)((int64_t)rax>>63);',
                    'cwd': 'rdx=(rdx&~0xffffull)|(uint16_t)((int16_t)rax>>15);'}[op]
        if op == 'xchg' or op == 'lock xchg':
            d, s = O(0), O(1)
            n = d.n or s.n
            if d.k == 'r' and s.k == 'r' and d.r == s.r and d.n == s.n:
                return self.st(d, self.ld(d, n), n) if n == 32 else ';'
            if s.k == 'm': d, s = s, d
            if d.k == 'm':
                return '{%s t=XCHG%d(%s,%s);%s}' % (U[n], n, d.addr, self.ld(s, n), self.st(s, 't', n))
            return '{%s t=%s;%s%s}' % (U[n], self.ld(d, n), self.st(d, self.ld(s, n), n), self.st(s, 't', n))
        if op == 'push':
            s = O(0)
            v = self.ld(s, 64) if s.k != 'i' else '(uint64_t)(int64_t)%d' % s.v
            return 'rsp-=8;S64(rsp,%s);' % v
        if op == 'pop':
            d = O(0)
            if d.k == 'r' and d.r == 'rsp': return 'rsp=(uint32_t)L64(rsp);'
            return '{uint64_t t=L64(rsp);rsp+=8;%s}' % self.st(d, 't', 64)
        if op == 'leave':
            return 'rsp=(uint32_t)rbp;rbp=L64(rsp);rsp+=8;'
        if op.startswith('cmov') and op[4:] in CC:
            d, s = O(0), O(1)
            if d.n == 32: return 'if(%s) %s else %s' % (CC[op[4:]], self.st(d, self.ld(s, 32), 32), self.st(d, self.ld(d, 32), 32))
            return 'if(%s) %s' % (CC[op[4:]], self.st(d, self.ld(s, d.n), d.n))
        if op.startswith('set') and op[3:] in CC:
            d = O(0); d.n = 8
            return self.st(d, '(%s)?1:0' % CC[op[3:]], 8)
        # --- aritmetica
        if op in ('add', 'sub', 'and', 'or', 'xor', 'cmp', 'test', 'adc', 'sbb', 'lock add', 'lock sub', 'lock and', 'lock or', 'lock xor'):
            base = op.split()[-1]
            d, s = O(0), O(1)
            n = d.n or s.n
            if n is None: raise Unimpl('tam')
            if d.k == 'm' and d.n is None: d.n = n
            A = self.ld(d, n)
            B = self.ld(s, n) if s.k != 'i' else '(%s)0x%xu%s' % (U[n], s.v & ((1 << n) - 1), 'll' if n == 64 else '')
            out = []
            if base == 'xor' and d.k == 'r' and s.k == 'r' and d.r == s.r and d.n == s.n and not d.hi and not s.hi:
                out.append(self.st(d, '0', n))
                self.flags_arith('logic', n, '0', '0', '(%s)0' % U[n], live, out)
                return ''.join(out)
            if base in ('cmp', 'test'):
                r = '(%s)(%s%s%s)' % (U[n], A, '-' if base == 'cmp' else '&', B)
                if not live: return ';'
                out.append('{%s a=%s,b=%s,r=(%s)(a%sb);' % (U[n], A, B, U[n], '-' if base == 'cmp' else '&'))
                self.flags_arith('sub' if base == 'cmp' else 'logic', n, 'a', 'b', 'r', live, out)
                out.append('}')
                return ''.join(out)
            sym = {'add': '+', 'sub': '-', 'and': '&', 'or': '|', 'xor': '^', 'adc': '+', 'sbb': '-'}[base]
            kind = {'add': 'add', 'sub': 'sub', 'adc': 'adc', 'sbb': 'sbb'}.get(base, 'logic')
            if d.k == 'r' and d.r == 'rsp' and n == 64:
                return 'rsp%s=(uint32_t)%s;' % (sym, B)
            extra = ''
            if base in ('adc', 'sbb'): extra = '%s(%s)cf' % (sym, U[n])
            out.append('{%s a=%s,b=%s,r=(%s)(a%sb%s);' % (U[n], A, B, U[n], sym, extra))
            out.append(self.st(d, 'r', n))
            self.flags_arith(kind, n, 'a', 'b', 'r', live, out, cin='cf')
            out.append('}')
            return ''.join(out)
        if op in ('inc', 'dec', 'neg', 'not', 'lock inc', 'lock dec'):
            base = op.split()[-1]
            d = O(0); n = d.n
            if n is None: raise Unimpl('tam')
            A = self.ld(d, n)
            r = {'inc': 'a+1', 'dec': 'a-1', 'neg': '0-a', 'not': '~a'}[base]
            out = ['{%s a=%s,r=(%s)(%s);' % (U[n], A, U[n], r), self.st(d, 'r', n)]
            if base != 'not': self.flags_arith(base, n, 'a', '0', 'r', live, out)
            out.append('}')
            return ''.join(out)
        if op in ('shl', 'sal', 'shr', 'sar', 'rol', 'ror'):
            d = O(0); n = d.n
            if len(ops) == 1: c = '1'
            else:
                s = O(1)
                c = str(s.v) if s.k == 'i' else '(uint8_t)rcx'
            m = 63 if n == 64 else 31
            out = ['{unsigned c=(%s)&%d;' % (c, m)]
            A = self.ld(d, n)
            if op in ('shl', 'sal'): r = '(%s)(a<<c)' % U[n]
            elif op == 'shr': r = '(%s)(a>>c)' % U[n]
            elif op == 'sar': r = '(%s)((%s)a>>c)' % (U[n], S[n])
            elif op == 'rol': r = '(%s)((a<<(c%%%d))|(a>>((%d-(c%%%d))%%%d)))' % (U[n], n, n, n, n)
            else: r = '(%s)((a>>(c%%%d))|(a<<((%d-(c%%%d))%%%d)))' % (U[n], n, n, n, n)
            if n < 32 and op in ('sar', 'shr', 'shl', 'sal'):
                pass
            out.append('%s a=%s;if(c){%s r=%s;%s' % (U[n], A, U[n], r, self.st(d, 'r', n)))
            if live:
                if 'cf' in live:
                    if op in ('shl', 'sal'): out.append('cf=(c<=%d)?(a>>(%d-c))&1:0;' % (n, n))
                    elif op == 'shr': out.append('cf=(a>>(c-1))&1;')
                    elif op == 'sar': out.append('cf=((%s)a>>(c-1))&1;' % S[n])
                    elif op == 'rol': out.append('cf=r&1;')
                    else: out.append('cf=(r>>%d)&1;' % (n - 1))
                if 'of' in live:
                    if op in ('shl', 'sal'): out.append('of=((r>>%d)&1)^((a>>(%d-c))&1);' % (n - 1, n))
                    elif op == 'shr': out.append('of=(a>>%d)&1;' % (n - 1))
                    elif op == 'sar': out.append('of=0;')
                    elif op == 'rol': out.append('of=((r>>%d)&1)^(r&1);' % (n - 1))
                    else: out.append('of=((r>>%d)^(r>>%d))&1;' % (n - 1, n - 2))
                if op in ('shl', 'sal', 'shr', 'sar'):
                    if 'zf' in live: out.append('zf=r==0;')
                    if 'sf' in live: out.append('sf=r>>%d;' % (n - 1))
                    if 'pf' in live: out.append('pf=PF(r);')
            out.append('}')
            if d.k == 'r' and n == 32: out.append('else{%s}' % self.st(d, 'a', 32))   # 32 bits: siempre se pone a cero la parte alta
            out.append('}')
            return ''.join(out)
        if op in ('shld', 'shrd'):
            d, s, c = O(0), O(1), O(2); n = d.n
            cc = str(c.v) if c.k == 'i' else '(uint8_t)rcx'
            m = 63 if n == 64 else 31
            if op == 'shld': r = '(%s)((a<<c)|(b>>(%d-c)))' % (U[n], n)
            else: r = '(%s)((a>>c)|(b<<(%d-c)))' % (U[n], n)
            out = ['{unsigned c=(%s)&%d;%s a=%s,b=%s;if(c){%s r=%s;%s' % (cc, m, U[n], self.ld(d, n), self.ld(s, n), U[n], r, self.st(d, 'r', n))]
            if 'cf' in live: out.append('cf=%s;' % ('(a>>(%d-c))&1' % n if op == 'shld' else '(a>>(c-1))&1'))
            if 'zf' in live: out.append('zf=r==0;')
            if 'sf' in live: out.append('sf=r>>%d;' % (n - 1))
            if 'of' in live: out.append('of=0;')
            if 'pf' in live: out.append('pf=PF(r);')
            out.append('}')
            if d.k == 'r' and n == 32: out.append('else{%s}' % self.st(d, 'a', 32))
            out.append('}')
            return ''.join(out)
        if op in ('rcl', 'rcr'):
            d = O(0); n = d.n
            c = '1' if len(ops) == 1 else (str(O(1).v) if O(1).k == 'i' else '(uint8_t)rcx')
            fn = 'RCL' if op == 'rcl' else 'RCR'
            ofc = ('of=((r>>%d)&1)^cf;' % (n - 1)) if op == 'rcl' else ('of=((a>>%d)&1)^c0;' % (n - 1))
            return '{%s a=%s;uint8_t c0=cf;unsigned c=(%s)&%d;%s r=%s%d(a,c,&cf);%sif(c==1){%s}}' % (U[n], self.ld(d, n), c, 63 if n == 64 else 31, U[n], fn, n, self.st(d, 'r', n), ofc)
        if op == 'imul':
            if len(ops) == 1:
                s = O(0); n = s.n
                if n == 64: return '{int64_t h;uint64_t l=IMUL128((int64_t)rax,(int64_t)%s,&h);rax=l;rdx=(uint64_t)h;cf=of=(h!=((int64_t)l>>63));}' % self.ld(s, 64)
                if n == 32: return '{int64_t p=(int64_t)(int32_t)rax*(int32_t)%s;rax=(uint32_t)p;rdx=(uint32_t)(p>>32);cf=of=(p!=(int32_t)p);}' % self.ld(s, 32)
                if n == 16: return '{int32_t p=(int32_t)(int16_t)rax*(int16_t)%s;rax=(rax&~0xffffull)|(uint16_t)p;rdx=(rdx&~0xffffull)|(uint16_t)(p>>16);cf=of=(p!=(int16_t)p);}' % self.ld(s, 16)
                if n == 8: return '{int16_t p=(int16_t)(int8_t)rax*(int8_t)%s;rax=(rax&~0xffffull)|(uint16_t)p;cf=of=(p!=(int8_t)p);}' % self.ld(s, 8)
            d = O(0); n = d.n
            if len(ops) == 2: A, B = self.ld(d, n), self.ld(O(1), n)
            else: A, B = self.ld(O(1), n), self.ld(O(2), n)
            if O(len(ops) - 1).k == 'i': B = '(%s)(%s)%d' % (U[n], S[n], O(len(ops) - 1).v)
            out = ['{%s a=%s,b=%s,r=(%s)(a*b);%s' % (U[n], A, B, U[n], self.st(d, 'r', n))]
            if 'cf' in live or 'of' in live:
                if n == 64: out.append('{int64_t h;IMUL128((int64_t)a,(int64_t)b,&h);cf=of=(h!=((int64_t)r>>63));}')
                else: out.append('{int64_t p=(int64_t)(%s)a*(int64_t)(%s)b;cf=of=(p!=(%s)p);}' % (S[n], S[n], S[n]))
            if 'zf' in live: out.append('zf=r==0;')
            if 'sf' in live: out.append('sf=r>>%d;' % (n - 1))
            out.append('}')
            return ''.join(out)
        if op == 'mul':
            s = O(0); n = s.n
            if n == 64: return '{uint64_t h;rax=MUL128(rax,%s,&h);rdx=h;cf=of=h!=0;}' % self.ld(s, 64)
            if n == 32: return '{uint64_t p=(uint64_t)(uint32_t)rax*(uint32_t)%s;rax=(uint32_t)p;rdx=(uint32_t)(p>>32);cf=of=(p>>32)!=0;}' % self.ld(s, 32)
            if n == 16: return '{uint32_t p=(uint32_t)(uint16_t)rax*(uint16_t)%s;rax=(rax&~0xffffull)|(uint16_t)p;rdx=(rdx&~0xffffull)|(uint16_t)(p>>16);cf=of=(p>>16)!=0;}' % self.ld(s, 16)
            if n == 8: return '{uint16_t p=(uint16_t)(uint8_t)rax*(uint8_t)%s;rax=(rax&~0xffffull)|p;cf=of=(p>>8)!=0;}' % self.ld(s, 8)
        if op in ('div', 'idiv'):
            s = O(0); n = s.n
            if n == 64: return '{uint64_t q,r;%s(rdx,rax,%s,&q,&r);rax=q;rdx=r;}' % ('DIV128' if op == 'div' else 'IDIV128', self.ld(s, 64))
            if n == 32:
                if op == 'div': return '{uint64_t nn=((uint64_t)(uint32_t)rdx<<32)|(uint32_t)rax;uint32_t dd=%s;rax=(uint32_t)(nn/dd);rdx=(uint32_t)(nn%%dd);}' % self.ld(s, 32)
                return '{int64_t nn=(int64_t)(((uint64_t)(uint32_t)rdx<<32)|(uint32_t)rax);int32_t dd=(int32_t)%s;rax=(uint32_t)(int32_t)(nn/dd);rdx=(uint32_t)(int32_t)(nn%%dd);}' % self.ld(s, 32)
            if n == 16:
                if op == 'div': return '{uint32_t nn=((uint32_t)(uint16_t)rdx<<16)|(uint16_t)rax;uint16_t dd=%s;rax=(rax&~0xffffull)|(uint16_t)(nn/dd);rdx=(rdx&~0xffffull)|(uint16_t)(nn%%dd);}' % self.ld(s, 16)
                return '{int32_t nn=(int32_t)(((uint32_t)(uint16_t)rdx<<16)|(uint16_t)rax);int16_t dd=(int16_t)%s;rax=(rax&~0xffffull)|(uint16_t)(nn/dd);rdx=(rdx&~0xffffull)|(uint16_t)(nn%%dd);}' % self.ld(s, 16)
            if n == 8:
                if op == 'div': return '{uint16_t nn=(uint16_t)rax;uint8_t dd=%s;rax=(rax&~0xffffull)|(uint8_t)(nn/dd)|((uint16_t)(uint8_t)(nn%%dd)<<8);}' % self.ld(s, 8)
                return '{int16_t nn=(int16_t)rax;int8_t dd=(int8_t)%s;rax=(rax&~0xffffull)|(uint8_t)(nn/dd)|((uint16_t)(uint8_t)(nn%%dd)<<8);}' % self.ld(s, 8)
        if op in ('bt', 'bts', 'btr', 'btc', 'lock bts', 'lock btr', 'lock btc'):
            base = op.split()[-1]
            d, s = O(0), O(1); n = d.n or 32
            if d.k == 'm' and s.k != 'i':
                # bt en memoria con indice de registro: direccion + (bit/8)
                sn = s.n
                adr = '(uint32_t)(%s+(uint32_t)((%s)%s>>3))' % (d.addr, S[sn], self.ld(s, sn))
                bit = '(%s&7)' % self.ld(s, sn)
                out = ['{uint32_t ad=%s;uint8_t v=L8(ad);unsigned b=%s;cf=(v>>b)&1;' % (adr, bit)]
                if base == 'bts': out.append('S8(ad,v|(1u<<b));')
                if base == 'btr': out.append('S8(ad,v&~(1u<<b));')
                if base == 'btc': out.append('S8(ad,v^(1u<<b));')
                out.append('}')
                return ''.join(out)
            b = ('%d' % (s.v % n)) if s.k == 'i' else '(%s&%d)' % (self.ld(s, n), n - 1)
            out = ['{%s v=%s;unsigned b=%s;cf=(v>>b)&1;' % (U[n], self.ld(d, n), b)]
            one = '((%s)1<<b)' % U[n]
            if base == 'bts': out.append(self.st(d, 'v|' + one, n))
            if base == 'btr': out.append(self.st(d, 'v&~' + one, n))
            if base == 'btc': out.append(self.st(d, 'v^' + one, n))
            out.append('}')
            return ''.join(out)
        if op in ('bsf', 'bsr', 'tzcnt', 'lzcnt', 'popcnt'):
            d, s = O(0), O(1); n = d.n
            v = self.ld(s, n)
            L = 'll' if n == 64 else ''
            if op == 'bsf': return '{%s v=%s;zf=v==0;if(v)%s}' % (U[n], v, self.st(d, '__builtin_ctz%s(v)' % L, n))
            if op == 'bsr': return '{%s v=%s;zf=v==0;if(v)%s}' % (U[n], v, self.st(d, '%d-__builtin_clz%s(v)' % ((63 if n == 64 else 31), L), n))
            if op == 'tzcnt': return '{%s v=%s;cf=v==0;%s zf=v&1;}' % (U[n], v, self.st(d, 'v?__builtin_ctz%s(v):%d' % (L, n), n))
            if op == 'lzcnt': return '{%s v=%s;cf=v==0;%s zf=(v>>%d)&1;}' % (U[n], v, self.st(d, 'v?__builtin_clz%s(v):%d' % (L, n), n), n - 1)
            return '{%s v=%s;%s zf=v==0;cf=of=sf=pf=0;}' % (U[n], v, self.st(d, '__builtin_popcount%s(v)' % L, n))
        if op == 'bswap':
            d = O(0)
            return self.st(d, '__builtin_bswap%d(%s)' % (d.n, self.ld(d, d.n)), d.n)
        if op in ('xadd', 'lock xadd'):
            d, s = O(0), O(1); n = d.n or s.n
            if d.k == 'm': return '{%s old=XADD%d(%s,%s);%s zf=(%s)(old+%s)==0;}' % (U[n], n, d.addr, self.ld(s, n), self.st(s, 'old', n), U[n], self.ld(s, n))
            return '{%s a=%s,b=%s;%s%s}' % (U[n], self.ld(d, n), self.ld(s, n), self.st(s, 'a', n), self.st(d, 'a+b', n))
        if op in ('cmpxchg', 'lock cmpxchg'):
            d, s = O(0), O(1); n = d.n or s.n
            ra = self.operand({64: 'rax', 32: 'eax', 16: 'ax', 8: 'al'}[n], a)
            if d.k == 'm':
                return '{%s exp=%s;%s old=CAS%d(%s,exp,%s);zf=old==exp;cf=exp<old;sf=(%s)(exp-old)>>%d;if(!zf){%s}}' % (U[n], self.ld(ra, n), U[n], n, d.addr, self.ld(s, n), U[n], n - 1, self.st(ra, 'old', n))
            return '{%s exp=%s,old=%s;zf=old==exp;if(zf){%s}else{%s}}' % (U[n], self.ld(ra, n), self.ld(d, n), self.st(d, self.ld(s, n), n), self.st(ra, 'old', n))
        if op in ('lahf',):
            return 'rax=(rax&~0xff00ull)|((uint64_t)((sf<<7)|(zf<<6)|(pf<<2)|2|cf)<<8);'
        if op == 'sahf':
            return '{uint8_t h=(uint8_t)(rax>>8);sf=h>>7&1;zf=h>>6&1;pf=h>>2&1;cf=h&1;}'
        if op == 'pushf':
            return 'rsp-=8;S64(rsp,(uint64_t)((of<<11)|(df<<10)|(sf<<7)|(zf<<6)|(pf<<2)|2|cf|0x200));'
        if op == 'popf':
            return '{uint64_t h=L64(rsp);rsp+=8;of=h>>11&1;df=h>>10&1;sf=h>>7&1;zf=h>>6&1;pf=h>>2&1;cf=h&1;}'
        if op in ('cpuid',):
            return 'CPUID(&rax,&rbx,&rcx,&rdx);'
        if op == 'rdtsc':
            return '{uint64_t t=RDTSC();rax=(uint32_t)t;rdx=(uint32_t)(t>>32);}'
        if op == 'xgetbv':
            return 'rax=0;rdx=0;'
        if op in ('jrcxz', 'jecxz'):
            tg = int(x, 16) - self.pe.base
            return 'if(%s==0) goto L_%x;' % ('rcx' if op == 'jrcxz' else '(uint32_t)rcx', tg)
        if op in ('loop',):
            tg = int(x, 16) - self.pe.base
            return 'if(--rcx) goto L_%x;' % tg
        # --- cadenas
        m = re.match(r'^(rep |repz |repe |repnz |repne )?(movs|stos|lods|scas|cmps)$', op)
        if m:
            return self.strop(m.group(1), m.group(2), ops, a)
        if op in ('ldmxcsr', 'vldmxcsr'):
            return 'g_mxcsr=%s;' % self.ld(O(0), 32)
        if op in ('stmxcsr', 'vstmxcsr'):
            o = O(0); return self.st(o, 'g_mxcsr', 32)
        r = self.sse(a, op, ops, O, live)
        if r is not None: return r
        raise Unimpl('op')

    def split(self, x):
        out, depth, cur = [], 0, ''
        for ch in x:
            if ch == '[': depth += 1
            if ch == ']': depth -= 1
            if ch == ',' and depth == 0: out.append(cur); cur = ''
            else: cur += ch
        if cur: out.append(cur)
        return [o.strip() for o in out]

    def strop(self, rep, kind, ops, a):
        sz = 8
        if ops:
            m = re.match(r'^(BYTE|WORD|DWORD|QWORD) PTR', ops[0])
            if m: sz = SZ[m.group(1)]
            elif ops[0] in REG: sz = REG[ops[0]][1]
            if len(ops) > 1:
                m = re.match(r'^(BYTE|WORD|DWORD|QWORD) PTR', ops[1])
                if m: sz = SZ[m.group(1)]
                elif ops[1] in REG: sz = REG[ops[1]][1]
        k = sz // 8
        if kind == 'movs':
            if rep: return 'REP_MOVS(&rdi,&rsi,&rcx,%d,df);' % k
            return 'MOVS1(&rdi,&rsi,%d,df);' % k
        if kind == 'stos':
            if rep: return 'REP_STOS(&rdi,&rcx,rax,%d,df);' % k
            return 'STOS1(&rdi,rax,%d,df);' % k
        raise Unimpl('cadena ' + kind)

    # ------------------------------------------------------------------ SSE
    def xv(self, o, n=128):
        """valor de un operando xmm o memoria (128 bits) como xmm_t"""
        if o.k == 'x': return 'X%d' % o.r
        if o.k == 'm':
            if n == 128: return 'LX(%s)' % o.addr
            if n == 64: return 'XQ(L64(%s))' % o.addr
            if n == 32: return 'XD(L32(%s))' % o.addr
        if o.k == 'r': return 'XQ(%s)' % self.ld(o, 64)
        raise Unimpl('xv')

    def vv(self, o):
        """los 128 bits como vector"""
        return 'X%d.v' % o.r if o.k == 'x' else 'LV(%s)' % o.addr

    def sse(self, a, op, ops, O, live):
        if op.startswith('v') and op not in ('vzeroupper',):
            raise Unimpl('avx')
        if op in ('movaps', 'movups', 'movdqa', 'movdqu', 'movapd', 'movupd', 'lddqu', 'movntdq', 'movntps', 'movntdqa'):
            d, s = O(0), O(1)
            if d.k == 'x': return 'X%d.v=%s;' % (d.r, self.vv(s))
            return 'SV(%s,X%d.v);' % (d.addr, s.r)
        if op in ('movss', 'movsd'):
            n = 32 if op == 'movss' else 64
            d, s = O(0), O(1)
            f = 'd' if n == 32 else 'q'
            if d.k == 'x' and s.k == 'x': return 'X%d.%s[0]=X%d.%s[0];' % (d.r, f, s.r, f)
            if d.k == 'x': return 'X%d.q[0]=L%d(%s);X%d.q[1]=0;' % (d.r, n, s.addr, d.r)
            return 'S%d(%s,X%d.%s[0]);' % (n, d.addr, s.r, f)
        if op in ('movd', 'movq'):
            d, s = O(0), O(1)
            n = 32 if op == 'movd' else 64
            if d.k == 'x' and s.k == 'x': return 'X%d.q[0]=X%d.q[0];X%d.q[1]=0;' % (d.r, s.r, d.r)
            if d.k == 'x':
                if s.k == 'r': n = s.n
                return 'X%d.q[0]=%s;X%d.q[1]=0;' % (d.r, self.ld(s, n), d.r)
            if d.k == 'r': n = d.n
            return self.st(d, 'X%d.%s[0]' % (s.r, 'd' if n == 32 else 'q'), n)
        if op in ('movlpd', 'movlps', 'movhpd', 'movhps'):
            d, s = O(0), O(1); i = 0 if 'l' in op[3] else 1
            if d.k == 'x': return 'X%d.q[%d]=L64(%s);' % (d.r, i, s.addr)
            return 'S64(%s,X%d.q[%d]);' % (d.addr, s.r, i)
        if op == 'movlhps': d, s = O(0), O(1); return 'X%d.q[1]=X%d.q[0];' % (d.r, s.r)
        if op == 'movhlps': d, s = O(0), O(1); return 'X%d.q[0]=X%d.q[1];' % (d.r, s.r)
        sc = {'addss': '+', 'subss': '-', 'mulss': '*', 'divss': '/', 'addsd': '+', 'subsd': '-', 'mulsd': '*', 'divsd': '/'}
        if op in sc:
            d, s = O(0), O(1)
            if op.endswith('ss'): return 'X%d.f[0]=X%d.f[0]%s%s;' % (d.r, d.r, sc[op], 'X%d.f[0]' % s.r if s.k == 'x' else 'LF(%s)' % s.addr)
            return 'X%d.fd[0]=X%d.fd[0]%s%s;' % (d.r, d.r, sc[op], 'X%d.fd[0]' % s.r if s.k == 'x' else 'LD(%s)' % s.addr)
        if op in ('minss', 'maxss', 'minsd', 'maxsd'):
            d, s = O(0), O(1)
            f = 'f' if op.endswith('ss') else 'fd'
            src = ('X%d.%s[0]' % (s.r, f)) if s.k == 'x' else ('LF(%s)' if f == 'f' else 'LD(%s)') % s.addr
            cmp = '<' if op.startswith('min') else '>'
            return '{__typeof__(X%d.%s[0]) a=X%d.%s[0],b=%s;X%d.%s[0]=(a%sb)?a:b;}' % (d.r, f, d.r, f, src, d.r, f, cmp)
        if op in ('sqrtss', 'sqrtsd'):
            d, s = O(0), O(1)
            if op == 'sqrtss': return 'X%d.f[0]=sqrtf(%s);' % (d.r, 'X%d.f[0]' % s.r if s.k == 'x' else 'LF(%s)' % s.addr)
            return 'X%d.fd[0]=sqrt(%s);' % (d.r, 'X%d.fd[0]' % s.r if s.k == 'x' else 'LD(%s)' % s.addr)
        if op in ('cvtsi2ss', 'cvtsi2sd'):
            d, s = O(0), O(1)
            n = s.n or 32
            v = '(%s)%s' % (S[n], self.ld(s, n))
            return ('X%d.f[0]=(float)%s;' if op == 'cvtsi2ss' else 'X%d.fd[0]=(double)%s;') % (d.r, v)
        if op in ('cvttss2si', 'cvttsd2si', 'cvtss2si', 'cvtsd2si'):
            d, s = O(0), O(1)
            src = ('X%d.%s[0]' % (s.r, 'f' if 'ss' in op else 'fd')) if s.k == 'x' else (('LF(%s)' if 'ss' in op else 'LD(%s)') % s.addr)
            fn = 'CVTT' if 'tt' in op else 'CVTR'
            return self.st(d, '%s%d(%s)' % (fn, d.n, src), d.n)
        if op == 'cvtss2sd':
            d, s = O(0), O(1)
            return 'X%d.fd[0]=(double)%s;' % (d.r, 'X%d.f[0]' % s.r if s.k == 'x' else 'LF(%s)' % s.addr)
        if op == 'cvtsd2ss':
            d, s = O(0), O(1)
            return 'X%d.f[0]=(float)%s;' % (d.r, 'X%d.fd[0]' % s.r if s.k == 'x' else 'LD(%s)' % s.addr)
        if op in ('comiss', 'ucomiss', 'comisd', 'ucomisd'):
            d, s = O(0), O(1)
            f = 'f' if op.endswith('ss') else 'fd'
            src = ('X%d.%s[0]' % (s.r, f)) if s.k == 'x' else ('LF(%s)' if f == 'f' else 'LD(%s)') % s.addr
            # con NaN (sin orden) zf=pf=cf=1: cada bandera sale de una sola comparacion
            fl = {'zf': 'zf=!__builtin_islessgreater(a,b);', 'cf': 'cf=!(a>=b);', 'pf': 'pf=__builtin_isunordered(a,b);', 'of': 'of=0;', 'sf': 'sf=0;'}
            return '{__typeof__(X%d.%s[0]) a=X%d.%s[0],b=%s;%s}' % (d.r, f, d.r, f, src, ''.join(fl[k] for k in FL if k in live))
        if op in ('cmpless', 'cmpltss', 'cmpeqss', 'cmpnltss', 'cmpnless', 'cmplesd', 'cmpltsd', 'cmpeqsd', 'cmpnltsd', 'cmpnlesd', 'cmpneqss', 'cmpneqsd', 'cmpunordss', 'cmpunordsd', 'cmpordsd', 'cmpordss'):
            d, s = O(0), O(1)
            sd = op.endswith('sd'); f = 'fd' if sd else 'f'; k = op[3:-2]
            src = ('X%d.%s[0]' % (s.r, f)) if s.k == 'x' else ('LD(%s)' if sd else 'LF(%s)') % s.addr
            cond = {'eq': 'a==b', 'lt': 'a<b', 'le': 'a<=b', 'neq': '!(a==b)', 'nlt': '!(a<b)', 'nle': '!(a<=b)', 'unord': '(a!=a||b!=b)', 'ord': '!(a!=a||b!=b)'}[k]
            return '{__typeof__(X%d.%s[0]) a=X%d.%s[0],b=%s;X%d.%s[0]=(%s)?%s:0;}' % (d.r, f, d.r, f, src, d.r, 'q' if sd else 'd', cond, '~0ull' if sd else '~0u')
        bit = {'andps': '&', 'andpd': '&', 'pand': '&', 'orps': '|', 'orpd': '|', 'por': '|', 'xorps': '^', 'xorpd': '^', 'pxor': '^'}
        if op in bit:
            d, s = O(0), O(1)
            if s.k == 'x' and d.r == s.r and bit[op] == '^': return 'X%d.q[0]=X%d.q[1]=0;' % (d.r, d.r)
            return 'X%d.v=X%d.v%s%s;' % (d.r, d.r, bit[op], self.vv(s))
        if op in ('andnps', 'andnpd', 'pandn'):
            d, s = O(0), O(1)
            return 'X%d.v=~X%d.v&%s;' % (d.r, d.r, self.vv(s))
        # empaquetadas: funciones de x64rt.h con el nombre de la instruccion
        packed = ('addps', 'subps', 'mulps', 'divps', 'minps', 'maxps', 'sqrtps', 'addpd', 'subpd', 'mulpd', 'divpd', 'minpd', 'maxpd',
                  'cvtps2pd', 'cvtpd2ps', 'cvtdq2ps', 'cvtdq2pd', 'cvttps2dq', 'cvtps2dq', 'cvttpd2dq', 'cvtpd2dq',
                  'paddb', 'paddw', 'paddd', 'paddq', 'psubb', 'psubw', 'psubd', 'psubq', 'pmullw', 'pmulld', 'pmulhw', 'pmulhuw', 'pmaddwd', 'pmuludq',
                  'pcmpeqb', 'pcmpeqw', 'pcmpeqd', 'pcmpgtb', 'pcmpgtw', 'pcmpgtd', 'punpcklbw', 'punpcklwd', 'punpckldq', 'punpcklqdq',
                  'punpckhbw', 'punpckhwd', 'punpckhdq', 'punpckhqdq', 'packuswb', 'packssdw', 'packsswb', 'packusdw', 'unpcklps', 'unpckhps', 'unpcklpd', 'unpckhpd',
                  'pminub', 'pmaxub', 'pminsw', 'pmaxsw', 'pavgb', 'pavgw', 'paddusb', 'paddusw', 'psubusb', 'psubusw', 'paddsw', 'psubsw', 'pabsd', 'pabsw', 'pabsb',
                  'pmovzxbw', 'pmovzxbd', 'pmovzxwd', 'pmovsxdq', 'pmovsxbd', 'pmovsxwd', 'pmovzxdq', 'haddps', 'pshufb', 'psadbw')
        if op in packed:
            d, s = O(0), O(1)
            n = 64 if op.startswith('pmov') and op[-2:] in ('bw', 'wd', 'dq') else (32 if op.startswith('pmov') else 128)
            src = self.xv(s, n if s.k == 'm' else 128)
            return 'X%d=x_%s(X%d,%s);' % (d.r, op, d.r, src)
        shifts = ('psllw', 'pslld', 'psllq', 'psrlw', 'psrld', 'psrlq', 'psraw', 'psrad', 'pslldq', 'psrldq')
        if op in shifts:
            d, s = O(0), O(1)
            c = str(s.v) if s.k == 'i' else ('((%s).q[0]>255?255u:(unsigned)(%s).q[0])' % (self.xv(s), self.xv(s)))
            return 'X%d=x_%s(X%d,%s);' % (d.r, op, d.r, c)
        if op in ('pshufd', 'pshuflw', 'pshufhw', 'shufps', 'shufpd', 'palignr', 'blendps', 'pblendw', 'roundss', 'roundsd'):
            d, s, i = O(0), O(1), O(2)
            if op in ('pshufd', 'pshuflw', 'pshufhw'):
                return 'X%d=x_%s(%s,%d);' % (d.r, op, self.xv(s), i.v)
            return 'X%d=x_%s(X%d,%s,%d);' % (d.r, op, d.r, self.xv(s), i.v)
        if op in ('pmovmskb', 'movmskps', 'movmskpd'):
            d, s = O(0), O(1)
            return self.st(d, 'x_%s(X%d)' % (op, s.r), d.n)
        if op in ('pextrw', 'pextrd', 'pextrb'):
            d, s, i = O(0), O(1), O(2)
            k = {'pextrw': ('w', 7, 16), 'pextrd': ('d', 3, 32), 'pextrb': ('b', 15, 8)}[op]
            v = 'X%d.%s[%d]' % (s.r, k[0], i.v & k[1])
            if d.k == 'r': return self.st(d, v, 32 if d.n >= 32 else d.n) if d.n != 64 else self.st(d, v, 64)
            return self.st(d, v, k[2])
        if op in ('pinsrw', 'pinsrb', 'pinsrd'):
            d, s, i = O(0), O(1), O(2)
            k = {'pinsrw': ('w', 7, 16), 'pinsrd': ('d', 3, 32), 'pinsrb': ('b', 15, 8)}[op]
            return 'X%d.%s[%d]=%s;' % (d.r, k[0], i.v & k[1], self.ld(s, k[2]))
        if op == 'movsldup' or op == 'movshdup' or op == 'movddup':
            raise Unimpl('sse3')
        return None


PAR = None


def prepara(f):
    g, op = PAR
    try:
        m = g.explore(f); live = g.liveness(m[0], f)
        g.rng = m[4]; op.prepare(f, m[0], m[1], live)
        return f, m + (live, op.usa[f]), op.fn.pop(f)
    except Exception: return f, None, None


def traduce(f):
    g = PAR[0]
    try: c, un, n = g.translate(f)
    except Exception as e:
        g.unimpl['FALLO ' + type(e).__name__ + ' ' + str(e)[:50]] += 1
        c = 'uint64_t %s(uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, uint32_t rsp){TRAP(0x%x);return 0;}' % (g.fname(f), f)
        if g.own(f): c += '\n' + g.gproto(f)[:-1] + '{TRAP(0x%x);return 0;}' % f
        un, n = 1, 1
    return f, c, un, n


def lote(a):
    fn, fs = a
    g = PAR[0]
    g.stats.clear(); g.unimpl.clear(); g.used_imports.clear()
    return [fn(f) for f in fs], g.stats, g.unimpl, g.used_imports


def par(fn, ctx, fs, g=None):
    """aplica fn a fs en procesos hijos (fork) y suma los contadores en g; el orden no cambia el resultado"""
    global PAR
    import multiprocessing as mp
    PAR = ctx; gc.collect(); gc.freeze(); out = []; keep = (collections.Counter(), collections.Counter(), set())
    lotes = [(fn, fs[i:i + 100]) for i in range(0, len(fs), 100)]
    with mp.get_context('fork').Pool(min(6, os.cpu_count() or 1)) as p:
        for r, s, u, im in p.imap(lote, lotes):
            out += r; keep[0].update(s); keep[1].update(u); keep[2].update(im)
    if g is not None: g.stats.update(keep[0]); g.unimpl.update(keep[1]); g.used_imports |= keep[2]
    return out


def pointed(pe, ins, order):
    """rvas de codigo de los que alguien toma la direccion (.reloc y lea): pueden llamarse por puntero"""
    r = set()
    for q in pe.relocs:
        v = pe.u64(q) - pe.base if pe.off(q) is not None else None
        if v is not None and pe.intext(v): r.add(v)
    r.update(t for a in order for op, x, t in [ins[a]] if t is not None and op == 'lea' and pe.intext(t))
    return r


def main():
    exe, dis, ftsv, outd = sys.argv[1:5]
    sample = float(sys.argv[5]) if len(sys.argv) > 5 and sys.argv[5] != '-' else None
    pe = PE(exe)
    ins, order = parse_dis(dis, pe.base)
    funcs = {}
    for l in open(ftsv):
        a, k = l.split()
        if not k.startswith('f'): funcs[int(a, 16)] = k
    g = Gen(pe, ins, order, funcs)
    g.used_imports = set()
    rfile = sys.argv[6] if len(sys.argv) > 6 else None
    if rfile and os.path.exists(rfile):
        for l in open(rfile):
            if l.strip():
                a, n = l.split()
                if n.startswith('hook:'):
                    g.hooks[int(a, 16)] = n[5:]; continue
                g.repl[int(a, 16)] = n; funcs.setdefault(int(a, 16), 'n')
    os.makedirs(outd, exist_ok=True)
    flist = sorted(f for f in funcs if f in ins and pe.intext(f))
    if sample:
        flist = [f for f in flist if (f * 2654435761) % 1000 < sample * 1000]
    # 1) volatiles de entrada (con x64opt los calcula el analisis entre funciones)
    generico = bool(os.environ.get('X64_GENERICO'))
    if generico:
        for f in flist:
            try:
                seen, jt, tails, missing, rng = g.explore(f)
                g.volin[f] = g.volatile_in(seen, f)
            except Exception as e:
                g.volin[f] = set(VOLIN)
    # 1b) firmas propias (x64opt.py); X64_GENERICO=1 lo desactiva
    if not generico:
        op = x64opt.Opt(g, flist)
        op.pointed = pointed(pe, ins, order) | set(g.hooks) | {pe.entry}
        op.guardas(); print('guardas', ['%x' % f for f in op.gfn], 'ranuras', ['%x' % q for q in op.slots])
        for f, m, F in par(prepara, (g, op), flist):
            if F is None: g.volin[f] = set(VOLIN)
            else: g.memo[f] = m[:6]; op.fn[f] = F; op.usa[f] = m[6]
        op.arity = x64opt.native_arity(os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'runtime'))
        t0 = time.time(); op.run(); g.opt = op; op.warm = None; print('analisis entre funciones %.0f s' % (time.time() - t0))
        for f in op.fn: g.volin[f] = {r for r in VOLIN if op.inb.get(f, 0) & x64opt.ALL(r)}
        h = collections.Counter(tuple(n for r, n in op.sig(f)) for f in op.fn)
        w = collections.Counter(sum(n // 32 for r, n in op.sig(f)) for f in op.fn)
        print('firmas: palabras de argumentos (antes 9)', sorted(w.items()), 'leen rax/r10/r11 al entrar', sum(1 for f in op.fn if g.volin[f]),
              'guardados de entrada quitados', sum(len(F.skip) for F in op.fn.values()))
    # 2) traduccion
    chunk, size, part = [], 0, 0
    tot_un = tot_ins = 0
    def flush():
        nonlocal chunk, size, part
        if not chunk: return
        with open(os.path.join(outd, 'f%04d.c' % part), 'w') as fo:
            fo.write('#include "x64rt.h"\n#include "protos.h"\n')
            fo.write('\n'.join(chunk))
        chunk, size = [], 0; part += 1
    done = []
    res = {f: (c, un, n) for f, c, un, n in par(traduce, (g,), [f for f in flist if f not in g.repl], g)}
    for f in flist:
        if f in g.repl:
            done.append(f); continue
        c, un, n = res[f]
        tot_un += un; tot_ins += n
        chunk.append(c); size += len(c); done.append(f)
        if size > (1 << 20): flush()
    flush()
    with open(os.path.join(outd, 'protos.h'), 'w') as fo:
        fo.write('#pragma once\n')
        for f in sorted(funcs):
            if f in ins and pe.intext(f):
                fo.write('uint64_t %s(uint64_t,uint64_t,uint64_t,uint64_t,uint32_t);\n' % g.fname(f))
                if g.own(f): fo.write(g.gproto(f) + '\n')
        for f in sorted(g.hooks):
            fo.write('uint64_t F_%x_orig(uint64_t,uint64_t,uint64_t,uint64_t,uint32_t);\n' % f)
        for nm in sorted(g.used_imports):
            fo.write('uint64_t imp_%s(uint64_t,uint64_t,uint64_t,uint64_t,uint32_t);\n' % nm)
    with open(os.path.join(outd, 'dispatch_tab.c'), 'w') as fo:
        fo.write('#include "x64rt.h"\n#include "protos.h"\nconst disp_t g_disp[] = {\n')
        for f in sorted(done): fo.write('{0x%x,%s},\n' % (f, g.fname(f)))
        fo.write('};\nconst unsigned g_ndisp = %d;\n' % len(done))
        imps = sorted(g.imports.items())
        fo.write('const imp_t g_imps[] = {\n')
        for slot, nm in imps:
            c = re.sub(r'[^A-Za-z0-9_]', '_', nm.replace('.dll', '').replace('.DLL', '').replace('!', '_'))
            fo.write('{0x%x,"%s",%s},\n' % (slot, nm, ('imp_' + c) if c in g.used_imports else '0'))
        fo.write('};\nconst unsigned g_nimps = %d;\n' % len(imps))
        fo.write('typedef struct { uint32_t rva; fn_t fn; } repl_t;\nconst repl_t g_repl_tab[] = {\n')
        for f, n in sorted(g.repl.items()): fo.write('{0x%x,%s},\n' % (f, n))
        fo.write('{0,0}};\nconst unsigned g_nrepl = %d;\n' % len(g.repl))
    with open(os.path.join(outd, 'imp_stubs.c'), 'w') as fo:
        fo.write('#include "x64rt.h"\nvoid esa_missing_import(const char *n);\n')
        for slot, nm in sorted(g.imports.items()):
            c = re.sub(r'[^A-Za-z0-9_]', '_', nm.replace('.dll', '').replace('.DLL', '').replace('!', '_'))
            if c in g.used_imports:
                fo.write('__attribute__((weak)) uint64_t imp_%s(uint64_t a,uint64_t b,uint64_t c,uint64_t d,uint32_t sp){(void)a;(void)b;(void)c;(void)d;(void)sp;esa_missing_import("%s");return 0;}\n' % (c, nm))
    with open(os.path.join(outd, 'imports_used.txt'), 'w') as fo:
        fo.write('\n'.join(sorted(g.used_imports)))
    print('funciones', len(done), 'instrucciones', tot_ins, 'sin traducir', tot_un, '(%.3f%%)' % (100.0 * tot_un / max(1, tot_ins)),
          'llamadas a destinos desconocidos', g.stats['call_unknown'], 'importaciones usadas', len(g.used_imports))
    for k, v in g.unimpl.most_common(60): print('  %6d %s' % (v, k))


if __name__ == '__main__':
    main()
