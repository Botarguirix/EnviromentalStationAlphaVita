"""Banco de pruebas del traductor: cada forma de instruccion del juego se ejecuta en la CPU x86-64 real
(ensamblador generado) y en su traduccion a C (x64c.Gen.instr), con estados aleatorios; se comparan
registros, flags definidos, xmm y memoria. Uso (WSL): fuzz_x64.py EXE DIS FUNCS OUTDIR [ejemplos_por_forma]"""
import collections, os, random, re, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from x64pe import PE, parse_dis
import x64c

R64 = x64c.R64
SKIP_OPS = ('call', 'ret', 'jmp', 'push', 'pop', 'leave', 'enter', 'cpuid', 'rdtsc', 'int3', 'nop', 'ud2', 'hlt', 'xgetbv',
            'pushf', 'popf', 'cld', 'std', 'ldmxcsr', 'stmxcsr', 'lock', 'pause', 'lfence', 'mfence', 'sfence')
# flags indefinidos por instruccion (no se comparan)
UNDEF = {'imul': 'zsp', 'mul': 'zsp', 'div': 'zscop', 'idiv': 'zscop', 'bsf': 'scop', 'bsr': 'scop', 'bt': 'zsop', 'bts': 'zsop',
         'btr': 'zsop', 'btc': 'zsop', 'tzcnt': 'sop', 'lzcnt': 'sop', 'shld': 'o', 'shrd': 'o', 'rol': 'zsp', 'ror': 'zsp',
         'rcl': 'zsp', 'rcr': 'zsp', 'popcnt': ''}
FLAGBIT = {'c': 1, 'p': 4, 'z': 0x40, 's': 0x80, 'o': 0x800}


def shape(op, x):
    t = re.sub(r'0x[0-9a-f]+|\b\d+\b', 'I', x)
    for r, (b, n, h) in sorted(x64c.REG.items(), key=lambda k: -len(k[0])):
        t = re.sub(r'\b%s\b' % r, 'r%d%s' % (n, 'h' if h else ''), t)
    t = re.sub(r'\bxmm\d+\b', 'x', t)
    return op + ' ' + t


def main():
    exe, dis, ftsv, outd = sys.argv[1:5]
    per = int(sys.argv[5]) if len(sys.argv) > 5 else 3
    pe = PE(exe); ins, order = parse_dis(dis, pe.base)
    funcs = {int(a, 16): k for a, k in (l.split() for l in open(ftsv)) if not k.startswith('f')}
    g = x64c.Gen(pe, ins, order, funcs); g.used_imports = set()
    g.rng = [(0, 1 << 32)]
    # instrucciones alcanzables: recorrer las funciones (muestra amplia)
    shapes = collections.defaultdict(list)
    random.seed(7)
    fl = sorted(f for f in funcs if f in ins and pe.intext(f))
    for f in fl:
        try: seen, jt, tails, missing, rng = g.explore(f)
        except Exception: continue
        for a in seen:
            op, x, t = ins[a]
            if op.startswith(('j', 'loop', 'rep', 'set')) and not op.startswith('set'): continue
            if op in SKIP_OPS or op.startswith(('lock', 'rex', 'v', 'f', 'rep ', 'movs', 'stos', 'lods', 'scas', 'cmps')) and op not in ('movsx', 'movsxd', 'movss', 'movsd'):
                continue
            if op in ('movsd',) and 'xmm' not in x: continue
            if re.search(r'\b(rsp|esp|sp|spl|rip)\b|gs:|fs:|ds:', x): continue
            m = re.findall(r'[+-]0x([0-9a-f]+)\]', x)
            if m and int(m[-1], 16) > 0x4000: continue
            k = shape(op, x)
            if len(shapes[k]) < per and x not in [e[1] for e in shapes[k]]:
                shapes[k].append((a, x, op))
    tests = []
    for k, exs in sorted(shapes.items()):
        for a, x, op in exs:
            try:
                c = g.instr(a, op, x, set(x64c.FL), {})
            except Exception as e:
                continue
            if 'TRAP' in c or 'CALLI' in c or 'imp_' in c or 'goto' in c or 'return' in c: continue
            tests.append((k, a, op, x, c))
    os.makedirs(outd, exist_ok=True)
    # ensamblador nativo
    S = ['.intel_syntax noprefix', '.text', '.globl g_st', '.data', 'g_st: .quad 0', 'g_tmp: .quad 0', '.text']
    regs_load = []
    for i, r in enumerate(R64):
        if r in ('rsp', 'rax'): continue
        regs_load.append('mov %s, [rax+%d]' % (r, 8 * i))
    for n, (k, a, op, x, c) in enumerate(tests):
        S.append('.globl nt_%d' % n); S.append('nt_%d:' % n)
        S += ['push rbx', 'push rbp', 'push r12', 'push r13', 'push r14', 'push r15']
        S.append('mov rax, [rip+g_st]')
        S.append('push qword ptr [rax+128]'); S.append('popfq')
        S += ['movdqu xmm%d, [rax+%d]' % (i, 136 + 16 * i) for i in range(16)]
        S += regs_load
        S.append('mov rax, [rax]')
        ins_txt = '%s %s' % (op, x)
        ins_txt = ins_txt.replace('movabs', 'movabs')
        S.append(ins_txt)
        S.append('mov [rip+g_tmp], rax'); S.append('pushfq'); S.append('mov rax, [rip+g_st]')
        S.append('pop qword ptr [rax+128]')
        S += ['mov [rax+%d], %s' % (8 * i, r) for i, r in enumerate(R64) if r not in ('rsp', 'rax')]
        S.append('mov rcx, [rip+g_tmp]'); S.append('mov [rax], rcx')
        S += ['movdqu [rax+%d], xmm%d' % (136 + 16 * i, i) for i in range(16)]
        S += ['pop r15', 'pop r14', 'pop r13', 'pop r12', 'pop rbp', 'pop rbx', 'ret']
    open(os.path.join(outd, 'nat.S'), 'w').write('\n'.join(S) + '\n')
    # C traducido
    C = ['#include "x64rt.h"', 'typedef struct { uint64_t r[16]; uint64_t fl; xmm_t x[16]; } st_t;',
         'uint32_t x64_teb(void){return 0;} void x64_trap(uint32_t a){(void)a;} fn_t x64_dispatch(uint64_t t){(void)t;return 0;}',
         'void x64_div128(uint64_t hi,uint64_t lo,uint64_t d,uint64_t*q,uint64_t*r){unsigned __int128 n=((unsigned __int128)hi<<64)|lo;*q=(uint64_t)(n/d);*r=(uint64_t)(n%d);}',
         'void CPUID(uint64_t*a,uint64_t*b,uint64_t*c,uint64_t*d){} uint64_t RDTSC(void){return 0;}',
         'uint8_t g_image[16]; __thread cpu_t t_cpu;']
    for n, (k, a, op, x, c) in enumerate(tests):
        C.append('void ct_%d(st_t *s) {' % n)
        C.append(' uint64_t ' + ','.join('%s=s->r[%d]' % (r, i) for i, r in enumerate(R64) if r != 'rsp') + '; uint32_t rsp=0;')
        C.append(' uint8_t cf=s->fl&1, pf=(s->fl>>2)&1, zf=(s->fl>>6)&1, sf=(s->fl>>7)&1, of=(s->fl>>11)&1, df=0;')
        C.append(' xmm_t ' + ','.join('X%d=s->x[%d]' % (i, i) for i in range(6, 16)) + ';')
        C.append(' for(int i=0;i<6;i++) g_x[i]=s->x[i];')
        C.append(' ' + c)
        C.append(' ' + ' '.join('s->r[%d]=%s;' % (i, r) for i, r in enumerate(R64) if r != 'rsp'))
        C.append(' s->fl=(s->fl&~0x8c5ull)|cf|(pf<<2)|(zf<<6)|(sf<<7)|((uint64_t)of<<11);')
        C.append(' for(int i=0;i<6;i++) s->x[i]=g_x[i]; ' + ' '.join('s->x[%d]=X%d;' % (i, i) for i in range(6, 16)))
        C.append(' (void)rsp;(void)df;}')
    open(os.path.join(outd, 'tr.c'), 'w').write('\n'.join(C) + '\n')
    # tabla y conductor
    D = ['#include <stdio.h>', '#include <stdlib.h>', '#include <string.h>', '#include <stdint.h>', '#include <sys/mman.h>',
         'typedef union { uint64_t q[2]; } xm; typedef struct { uint64_t r[16]; uint64_t fl; xm x[16]; } st_t;',
         'extern st_t *g_st;']
    for n in range(len(tests)): D.append('void nt_%d(void); void ct_%d(st_t*);' % (n, n))
    D.append('struct T { void (*n)(void); void (*c)(st_t*); const char *txt; uint64_t flmask; uint32_t memregs, idxregs; int isdiv, adj; };')
    D.append('static struct T T_[] = {')
    for n, (k, a, op, x, c) in enumerate(tests):
        base = op.split()[-1]
        und = UNDEF.get(base, '')
        if base in ('shl', 'shr', 'sar', 'sal', 'rol', 'ror', 'rcl', 'rcr') and not re.search(r',(0x1|1)$', x) and len(x.split(',')) > 1: und += 'o'
        if base in ('and', 'or', 'xor', 'test', 'neg', 'add', 'sub', 'cmp', 'inc', 'dec', 'adc', 'sbb'): pass
        mask = 0x8c5
        for ch in und: mask &= ~FLAGBIT[ch]
        mem = re.findall(r'\[([^\]]*)\]', x)
        mr = 0; mi = 0
        for e in mem:
            for t in re.findall(r'([a-z0-9]+)(\*\d)?', e):
                if t[0] in x64c.REG:
                    bit = 1 << R64.index(x64c.REG[t[0]][0])
                    if t[1]: mi |= bit
                    else: mr |= bit
        dd = re.findall(r'([+-])0x([0-9a-f]+)\]', x); disp = (int(dd[0][1], 16) * (-1 if dd[0][0] == '-' else 1)) if dd else 0
        adj = (-disp) % 16
        D.append('{nt_%d, ct_%d, "%x: %s %s", 0x%xull, 0x%x, 0x%x, %d, %d},' % (n, n, a, op, x.replace('"', ''), mask, mr, mi, base in ('div', 'idiv'), adj))
    D.append('};')
    D.append(r'''
#define WIN 0x30000
static uint64_t rnd(void) { return ((uint64_t)rand() << 62) ^ ((uint64_t)rand() << 31) ^ rand(); }
static uint64_t special[] = {0, 1, 0x7f, 0x80, 0xff, 0x7fff, 0x8000, 0xffff, 0x7fffffff, 0x80000000ull, 0xffffffffull, 0x100000000ull,
  0x7fffffffffffffffull, 0x8000000000000000ull, 0xffffffffffffffffull, 2, 3, 31, 32, 63, 64};
int main(int argc, char **argv) {
  uint8_t *mem = mmap((void*)0x10000000, 1<<21, PROT_READ|PROT_WRITE, MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED|MAP_32BIT, -1, 0);
  static st_t a, b; static uint8_t m0[WIN], mn[WIN]; uint8_t *w = mem + 0xF0000;
  int iters = argc > 1 ? atoi(argv[1]) : 300, bad = 0, badtests = 0, n = sizeof T_ / sizeof *T_;
  /* SEMILLA=n cambia los estados; PARTE=i TOTAL=n ejecuta solo una de cada n pruebas (para repartir entre procesos) */
  int parte = getenv("PARTE") ? atoi(getenv("PARTE")) : 0, total = getenv("TOTAL") ? atoi(getenv("TOTAL")) : 1;
  srand(getenv("SEMILLA") ? atoi(getenv("SEMILLA")) : 12345);
  for (int t = 0; t < n; t++) {
    if (t % total != parte) continue;
    int fails = 0;
    if (argc > 2) { fprintf(stderr, "PRUEBA %d %s\n", t, T_[t].txt); }
    for (int it = 0; it < iters && fails < 1; it++) {
      for (int i = 0; i < 16; i++) a.r[i] = (it % 3 == 0) ? special[rand() % 21] ^ (rand() % 2 ? 0 : rnd() & 0xff) : rnd();
      for (int i = 0; i < 16; i++) if (T_[t].idxregs >> i & 1) a.r[i] = (rand() % 4) * 16;
      for (int i = 0; i < 16; i++) if (T_[t].memregs >> i & 1) a.r[i] = 0x10100000ull + (rand() % 2048) * 16 + T_[t].adj;
      if (T_[t].isdiv) { a.r[2] = 0; a.r[0] &= 0x7fffffff; for (int i = 0; i < WIN; i += 8) { uint64_t v = (rnd() | 1) & 0x7fffffff; (void)v; } }
      a.fl = (rand() & 1) | ((rand() & 1) << 2) | ((rand() & 1) << 6) | ((rand() & 1) << 7) | ((uint64_t)(rand() & 1) << 11) | 2;
      for (int i = 0; i < 16; i++) { a.x[i].q[0] = rnd(); a.x[i].q[1] = rnd(); if (it % 4 == 1) { double d = (rand() % 2000 - 1000) / 7.0; float f = (float)d; memcpy(&a.x[i].q[0], &d, 8); memcpy(&a.x[i].q[1], &f, 4); } }
      for (int i = 0; i < WIN; i += 8) { uint64_t v = rnd(); if (T_[t].isdiv) v = (v | 1) & 0x7fffffff7fffffffull; memcpy(w + i, &v, 8); }
      if (T_[t].isdiv) for (int i = 0; i < 16; i++) if (i != 0 && i != 2 && !(T_[t].memregs >> i & 1)) a.r[i] = (a.r[i] | 1) & 0x7fffffffull;
      memcpy(m0, w, WIN); b = a;
      g_st = &a; T_[t].n();
      memcpy(mn, w, WIN); memcpy(w, m0, WIN);
      ct_X: T_[t].c(&b);
      int diff = 0; char why[256] = "";
      for (int i = 0; i < 16; i++) if (i != 4 && a.r[i] != b.r[i]) { diff = 1; snprintf(why, sizeof why, "r%d nativo %llx traducido %llx", i, (unsigned long long)a.r[i], (unsigned long long)b.r[i]); break; }
      if (!diff && ((a.fl ^ b.fl) & T_[t].flmask)) { diff = 1; snprintf(why, sizeof why, "flags nativo %llx traducido %llx", (unsigned long long)(a.fl & 0x8c5), (unsigned long long)(b.fl & 0x8c5)); }
      for (int i = 0; i < 16 && !diff; i++) if (memcmp(&a.x[i], &b.x[i], 16)) { diff = 1; snprintf(why, sizeof why, "xmm%d nativo %016llx%016llx traducido %016llx%016llx", i, (unsigned long long)a.x[i].q[1], (unsigned long long)a.x[i].q[0], (unsigned long long)b.x[i].q[1], (unsigned long long)b.x[i].q[0]); }
      if (!diff && memcmp(mn, w, WIN)) { diff = 1; snprintf(why, sizeof why, "memoria distinta"); }
      if (diff) { fails++; bad++; printf("DISTINTO %s :: %s\n", T_[t].txt, why); }
    }
    if (fails) badtests++;
  }
  printf("pruebas %d, distintas %d\n", n, badtests);
  return 0;
}
''')
    D = [l.replace('ct_X: ', '') for l in D]
    open(os.path.join(outd, 'drv.c'), 'w').write('\n'.join(D) + '\n')
    print('formas', len(shapes), 'pruebas', len(tests))


if __name__ == '__main__':
    main()
