/* Runtime del codigo traducido por x64c.py (x86-64 -> C). Herramienta propia: no contiene nada del juego.
 * Se compila igual en la Vita (arm-vita-eabi-gcc) y en el arnes de PC (gcc -m32): en los dos los punteros son de 32 bits. */
#pragma once
#include <stdint.h>
#include <string.h>
#include <math.h>

/* vista vectorial: con ella gcc copia los xmm con una instruccion NEON y guarda en registros las variables locales
   (sin ella, cada copia de 16 bytes daba varias idas y vueltas por la pila) */
#ifdef __ARM_NEON
#include <arm_neon.h>
typedef uint8x16_t vec_t;
#else
typedef uint8_t vec_t __attribute__((vector_size(16), aligned(8)));
#endif
typedef union {
    vec_t v;
    uint64_t q[2]; int64_t sq[2]; uint32_t d[4]; int32_t sd[4]; uint16_t w[8]; int16_t sw[8];
    uint8_t b[16]; int8_t sb[16]; float f[4]; double fd[2];
} xmm_t;

typedef uint64_t (*fn_t)(uint64_t, uint64_t, uint64_t, uint64_t, uint32_t);
typedef struct { uint32_t rva; fn_t fn; } disp_t;
typedef struct { uint32_t slot; const char *name; fn_t fn; } imp_t;

/* la imagen del juego (secciones del .exe), reubicada al arrancar */
extern uint8_t g_image[];
#define IMG ((uint32_t)(uintptr_t)g_image)

/* estado volatil por hilo: xmm0-5 y rax/r10/r11 de entrada. En la Vita, puntero en r9 (-ffixed-r9: casi gratis);
   en el arnes de PC, __thread. Compartirlo entre hilos corrompia floats y punteros (audio en otro hilo). */
typedef struct { xmm_t x[6]; uint64_t rax, r10, r11; uint32_t mxcsr, pad; void *dcache; volatile uint32_t prof; } cpu_t;
#ifdef __vita__
register cpu_t *g_cpu __asm__("r9");
#else
extern __thread cpu_t t_cpu;
#define g_cpu (&t_cpu)
#endif
#define g_x (g_cpu->x)
#define X0 g_cpu->x[0]
#define X1 g_cpu->x[1]
#define X2 g_cpu->x[2]
#define X3 g_cpu->x[3]
#define X4 g_cpu->x[4]
#define X5 g_cpu->x[5]
#define g_rax (g_cpu->rax)
#define g_r10 (g_cpu->r10)
#define g_r11 (g_cpu->r11)
#define g_mxcsr (g_cpu->mxcsr)
uint32_t x64_teb(void);            /* TEB falso del hilo actual: gs:[...] (pocos accesos: TLS de la CRT) */
#define GS(a) ((uint32_t)(x64_teb() + (uint32_t)(a)))

#if defined(ESA_HOST64)
extern uint8_t g_native_mask[]; extern int g_native_all;
extern uint32_t g_trace[256]; extern unsigned g_trace_i;
uint64_t host64_call_native(uint32_t rva, uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, uint32_t sp);
#define FENTER(a) do { g_trace[g_trace_i++ & 255] = (a); if (g_native_all || g_native_mask[(a) >> 4]) { g_rax = rax; g_r10 = r10; g_r11 = r11; return host64_call_native((a), rcx, rdx, r8, r9, rsp); } } while (0)
#elif defined(X64_PROF)
/* perfilador por muestreo: ultima funcion en la que entro cada hilo (runtime/main.c la muestrea en el hilo principal) */
#define FENTER(a) (g_cpu->prof = (a))
#define FVUELVE(a) (g_cpu->prof = (a))
#elif defined(X64_TRACE)
extern uint32_t g_trace[256]; extern unsigned g_trace_i;
#define FENTER(a) (g_trace[g_trace_i++ & 255] = (a))
#else
#define FENTER(a) ((void)0)
#endif
#ifndef FVUELVE
#define FVUELVE(a) ((void)0)
#endif
__attribute__((noreturn)) void x64_trap(uint32_t rva);
#define TRAP(a) x64_trap(a)
fn_t x64_dispatch(uint64_t target);

static inline uint64_t CALLI(uint64_t t, uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, uint32_t rsp,
                             uint64_t rax, uint64_t r10, uint64_t r11) {
    g_rax = rax; g_r10 = r10; g_r11 = r11;
    return x64_dispatch(t)(rcx, rdx, r8, r9, rsp);
}

/* llamada por puntero sin rax/r10/r11 (el ABI no los pasa; __guard_dispatch_icall lee g_rax, que pone quien llama) */
#define CALLN(t, a, b, c, d, sp) (x64_dispatch(t)((a), (b), (c), (d), (sp)))

/* memoria: el juego no alinea; memcpy de tamano fijo da cargas sin alinear seguras en ARMv7 */
#define PTR(a) ((void *)(uintptr_t)(uint32_t)(a))
static inline uint8_t L8(uint32_t a) { return *(volatile uint8_t *)PTR(a); }
static inline uint16_t L16(uint32_t a) { uint16_t v; memcpy(&v, PTR(a), 2); return v; }
static inline uint32_t L32(uint32_t a) { uint32_t v; memcpy(&v, PTR(a), 4); return v; }
static inline uint64_t L64(uint32_t a) { uint64_t v; memcpy(&v, PTR(a), 8); return v; }
static inline float LF(uint32_t a) { float v; memcpy(&v, PTR(a), 4); return v; }
static inline double LD(uint32_t a) { double v; memcpy(&v, PTR(a), 8); return v; }
static inline xmm_t LX(uint32_t a) { xmm_t v; memcpy(&v, PTR(a), 16); return v; }
static inline void S8(uint32_t a, uint8_t v) { *(uint8_t *)PTR(a) = v; }
static inline void S16(uint32_t a, uint16_t v) { memcpy(PTR(a), &v, 2); }
static inline void S32(uint32_t a, uint32_t v) { memcpy(PTR(a), &v, 4); }
static inline void S64(uint32_t a, uint64_t v) { memcpy(PTR(a), &v, 8); }
static inline void SX(uint32_t a, xmm_t v) { memcpy(PTR(a), &v, 16); }
#ifdef __ARM_NEON
static inline vec_t LV(uint32_t a) { return vld1q_u8((const uint8_t *)PTR(a)); }
static inline void SV(uint32_t a, vec_t v) { vst1q_u8((uint8_t *)PTR(a), v); }
#else
static inline vec_t LV(uint32_t a) { vec_t v; memcpy(&v, PTR(a), 16); return v; }
static inline void SV(uint32_t a, vec_t v) { memcpy(PTR(a), &v, 16); }
#endif
static inline xmm_t XQ(uint64_t v) { xmm_t x; x.q[0] = v; x.q[1] = 0; return x; }
static inline xmm_t XD(uint32_t v) { xmm_t x; x.q[0] = v; x.q[1] = 0; return x; }
#define XZQ XQ
#define XZD XD

static inline uint8_t PF(uint64_t r) { return !__builtin_parity((unsigned)(r & 0xff)); }

/* multiplicacion y division de 128 bits (sin __int128 en ARM de 32 bits) */
static inline uint64_t MUL128(uint64_t a, uint64_t b, uint64_t *hi) {
    uint64_t al = (uint32_t)a, ah = a >> 32, bl = (uint32_t)b, bh = b >> 32;
    uint64_t ll = al * bl, lh = al * bh, hl = ah * bl, hh = ah * bh;
    uint64_t mid = (ll >> 32) + (uint32_t)lh + (uint32_t)hl;
    *hi = hh + (lh >> 32) + (hl >> 32) + (mid >> 32);
    return (mid << 32) | (uint32_t)ll;
}
static inline uint64_t IMUL128(int64_t a, int64_t b, int64_t *hi) {
    uint64_t h; uint64_t l = MUL128((uint64_t)a, (uint64_t)b, &h);
    if (a < 0) h -= (uint64_t)b;
    if (b < 0) h -= (uint64_t)a;
    *hi = (int64_t)h; return l;
}
void x64_div128(uint64_t hi, uint64_t lo, uint64_t d, uint64_t *q, uint64_t *r);
static inline void DIV128(uint64_t hi, uint64_t lo, uint64_t d, uint64_t *q, uint64_t *r) {
    if (hi == 0) { *q = lo / d; *r = lo % d; } else x64_div128(hi, lo, d, q, r);
}
static inline void IDIV128(uint64_t hi, uint64_t lo, uint64_t d, uint64_t *q, uint64_t *r) {
    if ((int64_t)hi == ((int64_t)lo >> 63)) {
        *q = (uint64_t)((int64_t)lo / (int64_t)d); *r = (uint64_t)((int64_t)lo % (int64_t)d);
    } else {
        int neg = (int64_t)hi < 0, dn = (int64_t)d < 0; uint64_t uq, ur;
        if (neg) { lo = ~lo + 1; hi = ~hi + (lo == 0); }
        x64_div128(hi, lo, dn ? (uint64_t)(-(int64_t)d) : d, &uq, &ur);
        *q = (neg != dn) ? (uint64_t)(-(int64_t)uq) : uq; *r = neg ? (uint64_t)(-(int64_t)ur) : ur;
    }
}

#define RCX_(N, T) \
static inline T RCL##N(T a, unsigned c, uint8_t *cf) { while (c--) { uint8_t o = a >> (N - 1); a = (T)((a << 1) | *cf); *cf = o; } return a; } \
static inline T RCR##N(T a, unsigned c, uint8_t *cf) { while (c--) { uint8_t o = a & 1; a = (T)((a >> 1) | ((T)*cf << (N - 1))); *cf = o; } return a; }
RCX_(8, uint8_t) RCX_(16, uint16_t) RCX_(32, uint32_t) RCX_(64, uint64_t)

/* conversiones con la semantica de x86: fuera de rango o NaN -> "indefinido entero" */
static inline uint32_t CVTT32(double v) { return (v != v || v >= 2147483648.0 || v < -2147483648.0) ? 0x80000000u : (uint32_t)(int32_t)v; }
static inline uint64_t CVTT64(double v) { return (v != v || v >= 9223372036854775808.0 || v < -9223372036854775808.0) ? 0x8000000000000000ull : (uint64_t)(int64_t)v; }
static inline uint32_t CVTR32(double v) { return CVTT32(nearbyint(v)); }
static inline uint64_t CVTR64(double v) { return CVTT64(nearbyint(v)); }

/* atomicas (lock) */
#define ATOM_(N, T) \
static inline T XCHG##N(uint32_t a, T v) { return __atomic_exchange_n((T *)PTR(a), v, __ATOMIC_SEQ_CST); } \
static inline T XADD##N(uint32_t a, T v) { return __atomic_fetch_add((T *)PTR(a), v, __ATOMIC_SEQ_CST); } \
static inline T CAS##N(uint32_t a, T e, T v) { __atomic_compare_exchange_n((T *)PTR(a), &e, v, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST); return e; }
ATOM_(8, uint8_t) ATOM_(16, uint16_t) ATOM_(32, uint32_t) ATOM_(64, uint64_t)

/* cadenas */
static inline void REP_MOVS(uint64_t *di, uint64_t *si, uint64_t *cx, int k, int df) {
    uint32_t n = (uint32_t)*cx * k;
    if (!df) { memmove(PTR(*di), PTR(*si), n); *di += n; *si += n; }
    else { while (*cx) { memmove(PTR(*di), PTR(*si), k); *di -= k; *si -= k; (*cx)--; } return; }
    *cx = 0;
}
static inline void MOVS1(uint64_t *di, uint64_t *si, int k, int df) {
    memmove(PTR(*di), PTR(*si), k); if (df) { *di -= k; *si -= k; } else { *di += k; *si += k; }
}
static inline void REP_STOS(uint64_t *di, uint64_t *cx, uint64_t ax, int k, int df) {
    uint32_t n = (uint32_t)*cx;
    if (k == 1 && !df) { memset(PTR(*di), (uint8_t)ax, n); *di += n; *cx = 0; return; }
    while (n--) { memcpy(PTR(*di), &ax, k); *di += df ? -k : k; }
    *cx = 0;
}
static inline void STOS1(uint64_t *di, uint64_t ax, int k, int df) { memcpy(PTR(*di), &ax, k); *di += df ? -k : k; }

void CPUID(uint64_t *a, uint64_t *b, uint64_t *c, uint64_t *d);
uint64_t RDTSC(void);

/* ---- SSE empaquetado: versiones genericas (gcc las vectoriza con NEON donde puede) ---- */
#define XOP2(name, T, n, field, expr) \
static inline xmm_t x_##name(xmm_t a, xmm_t b) { xmm_t r; for (int i = 0; i < n; i++) { T x = a.field[i], y = b.field[i]; r.field[i] = (expr); } return r; }
XOP2(addps, float, 4, f, x + y) XOP2(subps, float, 4, f, x - y) XOP2(mulps, float, 4, f, x * y) XOP2(divps, float, 4, f, x / y)
XOP2(minps, float, 4, f, x < y ? x : y) XOP2(maxps, float, 4, f, x > y ? x : y)
XOP2(addpd, double, 2, fd, x + y) XOP2(subpd, double, 2, fd, x - y) XOP2(mulpd, double, 2, fd, x * y) XOP2(divpd, double, 2, fd, x / y)
XOP2(minpd, double, 2, fd, x < y ? x : y) XOP2(maxpd, double, 2, fd, x > y ? x : y)
XOP2(paddb, uint8_t, 16, b, x + y) XOP2(paddw, uint16_t, 8, w, x + y) XOP2(paddd, uint32_t, 4, d, x + y) XOP2(paddq, uint64_t, 2, q, x + y)
XOP2(psubb, uint8_t, 16, b, x - y) XOP2(psubw, uint16_t, 8, w, x - y) XOP2(psubd, uint32_t, 4, d, x - y) XOP2(psubq, uint64_t, 2, q, x - y)
XOP2(pmullw, uint16_t, 8, w, (uint16_t)(x * y)) XOP2(pmulld, uint32_t, 4, d, x * y)
XOP2(pmulhw, int16_t, 8, sw, (int16_t)(((int32_t)x * y) >> 16)) XOP2(pmulhuw, uint16_t, 8, w, (uint16_t)(((uint32_t)x * y) >> 16))
XOP2(pcmpeqb, uint8_t, 16, b, x == y ? 0xff : 0) XOP2(pcmpeqw, uint16_t, 8, w, x == y ? 0xffff : 0) XOP2(pcmpeqd, uint32_t, 4, d, x == y ? ~0u : 0)
XOP2(pcmpgtb, int8_t, 16, sb, x > y ? -1 : 0) XOP2(pcmpgtw, int16_t, 8, sw, x > y ? -1 : 0) XOP2(pcmpgtd, int32_t, 4, sd, x > y ? -1 : 0)
XOP2(pminub, uint8_t, 16, b, x < y ? x : y) XOP2(pmaxub, uint8_t, 16, b, x > y ? x : y)
XOP2(pminsw, int16_t, 8, sw, x < y ? x : y) XOP2(pmaxsw, int16_t, 8, sw, x > y ? x : y)
XOP2(pavgb, uint8_t, 16, b, (uint8_t)((x + y + 1) >> 1)) XOP2(pavgw, uint16_t, 8, w, (uint16_t)((x + y + 1) >> 1))
XOP2(paddusb, uint8_t, 16, b, x + y > 255 ? 255 : x + y) XOP2(paddusw, uint16_t, 8, w, x + y > 65535 ? 65535 : x + y)
XOP2(psubusb, uint8_t, 16, b, x > y ? x - y : 0) XOP2(psubusw, uint16_t, 8, w, x > y ? x - y : 0)
XOP2(paddsw, int16_t, 8, sw, x + y > 32767 ? 32767 : (x + y < -32768 ? -32768 : x + y))
XOP2(psubsw, int16_t, 8, sw, x - y > 32767 ? 32767 : (x - y < -32768 ? -32768 : x - y))
static inline xmm_t x_sqrtps(xmm_t a, xmm_t b) { xmm_t r; for (int i = 0; i < 4; i++) r.f[i] = sqrtf(b.f[i]); return r; }
static inline xmm_t x_pabsd(xmm_t a, xmm_t b) { xmm_t r; for (int i = 0; i < 4; i++) r.sd[i] = b.sd[i] < 0 ? -b.sd[i] : b.sd[i]; return r; }
static inline xmm_t x_pabsw(xmm_t a, xmm_t b) { xmm_t r; for (int i = 0; i < 8; i++) r.sw[i] = b.sw[i] < 0 ? -b.sw[i] : b.sw[i]; return r; }
static inline xmm_t x_pabsb(xmm_t a, xmm_t b) { xmm_t r; for (int i = 0; i < 16; i++) r.sb[i] = b.sb[i] < 0 ? -b.sb[i] : b.sb[i]; return r; }
static inline xmm_t x_pmaddwd(xmm_t a, xmm_t b) { xmm_t r; for (int i = 0; i < 4; i++) r.sd[i] = a.sw[2*i] * b.sw[2*i] + a.sw[2*i+1] * b.sw[2*i+1]; return r; }
static inline xmm_t x_pmuludq(xmm_t a, xmm_t b) { xmm_t r; r.q[0] = (uint64_t)a.d[0] * b.d[0]; r.q[1] = (uint64_t)a.d[2] * b.d[2]; return r; }
static inline xmm_t x_psadbw(xmm_t a, xmm_t b) { xmm_t r; for (int h = 0; h < 2; h++) { unsigned s = 0; for (int i = 0; i < 8; i++) { int d = a.b[8*h+i] - b.b[8*h+i]; s += d < 0 ? -d : d; } r.q[h] = s; } return r; }
static inline xmm_t x_haddps(xmm_t a, xmm_t b) { xmm_t r; r.f[0] = a.f[0] + a.f[1]; r.f[1] = a.f[2] + a.f[3]; r.f[2] = b.f[0] + b.f[1]; r.f[3] = b.f[2] + b.f[3]; return r; }
static inline xmm_t x_pshufb(xmm_t a, xmm_t b) { xmm_t r; for (int i = 0; i < 16; i++) r.b[i] = (b.b[i] & 0x80) ? 0 : a.b[b.b[i] & 15]; return r; }
/* conversiones */
static inline xmm_t x_cvtps2pd(xmm_t a, xmm_t b) { xmm_t r; r.fd[0] = b.f[0]; r.fd[1] = b.f[1]; return r; }
static inline xmm_t x_cvtpd2ps(xmm_t a, xmm_t b) { xmm_t r; r.f[0] = (float)b.fd[0]; r.f[1] = (float)b.fd[1]; r.q[1] = 0; return r; }
static inline xmm_t x_cvtdq2ps(xmm_t a, xmm_t b) { xmm_t r; for (int i = 0; i < 4; i++) r.f[i] = (float)b.sd[i]; return r; }
static inline xmm_t x_cvtdq2pd(xmm_t a, xmm_t b) { xmm_t r; r.fd[0] = b.sd[0]; r.fd[1] = b.sd[1]; return r; }
static inline xmm_t x_cvttps2dq(xmm_t a, xmm_t b) { xmm_t r; for (int i = 0; i < 4; i++) r.d[i] = CVTT32(b.f[i]); return r; }
static inline xmm_t x_cvtps2dq(xmm_t a, xmm_t b) { xmm_t r; for (int i = 0; i < 4; i++) r.d[i] = CVTR32(b.f[i]); return r; }
static inline xmm_t x_cvttpd2dq(xmm_t a, xmm_t b) { xmm_t r; r.d[0] = CVTT32(b.fd[0]); r.d[1] = CVTT32(b.fd[1]); r.q[1] = 0; return r; }
static inline xmm_t x_cvtpd2dq(xmm_t a, xmm_t b) { xmm_t r; r.d[0] = CVTR32(b.fd[0]); r.d[1] = CVTR32(b.fd[1]); r.q[1] = 0; return r; }
/* intercalados y empaquetados */
static inline xmm_t x_punpcklbw(xmm_t a, xmm_t b) { xmm_t r; for (int i = 0; i < 8; i++) { r.b[2*i] = a.b[i]; r.b[2*i+1] = b.b[i]; } return r; }
static inline xmm_t x_punpckhbw(xmm_t a, xmm_t b) { xmm_t r; for (int i = 0; i < 8; i++) { r.b[2*i] = a.b[8+i]; r.b[2*i+1] = b.b[8+i]; } return r; }
static inline xmm_t x_punpcklwd(xmm_t a, xmm_t b) { xmm_t r; for (int i = 0; i < 4; i++) { r.w[2*i] = a.w[i]; r.w[2*i+1] = b.w[i]; } return r; }
static inline xmm_t x_punpckhwd(xmm_t a, xmm_t b) { xmm_t r; for (int i = 0; i < 4; i++) { r.w[2*i] = a.w[4+i]; r.w[2*i+1] = b.w[4+i]; } return r; }
static inline xmm_t x_punpckldq(xmm_t a, xmm_t b) { xmm_t r; r.d[0] = a.d[0]; r.d[1] = b.d[0]; r.d[2] = a.d[1]; r.d[3] = b.d[1]; return r; }
static inline xmm_t x_punpckhdq(xmm_t a, xmm_t b) { xmm_t r; r.d[0] = a.d[2]; r.d[1] = b.d[2]; r.d[2] = a.d[3]; r.d[3] = b.d[3]; return r; }
static inline xmm_t x_punpcklqdq(xmm_t a, xmm_t b) { xmm_t r; r.q[0] = a.q[0]; r.q[1] = b.q[0]; return r; }
static inline xmm_t x_punpckhqdq(xmm_t a, xmm_t b) { xmm_t r; r.q[0] = a.q[1]; r.q[1] = b.q[1]; return r; }
#define x_unpcklps x_punpckldq
#define x_unpckhps x_punpckhdq
#define x_unpcklpd x_punpcklqdq
#define x_unpckhpd x_punpckhqdq
static inline uint8_t sat_u8(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }
static inline int8_t sat_s8(int v) { return v < -128 ? -128 : v > 127 ? 127 : v; }
static inline int16_t sat_s16(int v) { return v < -32768 ? -32768 : v > 32767 ? 32767 : v; }
static inline uint16_t sat_u16(int v) { return v < 0 ? 0 : v > 65535 ? 65535 : v; }
static inline xmm_t x_packuswb(xmm_t a, xmm_t b) { xmm_t r; for (int i = 0; i < 8; i++) { r.b[i] = sat_u8(a.sw[i]); r.b[8+i] = sat_u8(b.sw[i]); } return r; }
static inline xmm_t x_packsswb(xmm_t a, xmm_t b) { xmm_t r; for (int i = 0; i < 8; i++) { r.sb[i] = sat_s8(a.sw[i]); r.sb[8+i] = sat_s8(b.sw[i]); } return r; }
static inline xmm_t x_packssdw(xmm_t a, xmm_t b) { xmm_t r; for (int i = 0; i < 4; i++) { r.sw[i] = sat_s16(a.sd[i]); r.sw[4+i] = sat_s16(b.sd[i]); } return r; }
static inline xmm_t x_packusdw(xmm_t a, xmm_t b) { xmm_t r; for (int i = 0; i < 4; i++) { r.w[i] = sat_u16(a.sd[i]); r.w[4+i] = sat_u16(b.sd[i]); } return r; }
static inline xmm_t x_pmovzxbw(xmm_t a, xmm_t b) { xmm_t r; for (int i = 0; i < 8; i++) r.w[i] = b.b[i]; return r; }
static inline xmm_t x_pmovzxbd(xmm_t a, xmm_t b) { xmm_t r; for (int i = 0; i < 4; i++) r.d[i] = b.b[i]; return r; }
static inline xmm_t x_pmovzxwd(xmm_t a, xmm_t b) { xmm_t r; for (int i = 0; i < 4; i++) r.d[i] = b.w[i]; return r; }
static inline xmm_t x_pmovzxdq(xmm_t a, xmm_t b) { xmm_t r; r.q[0] = b.d[0]; r.q[1] = b.d[1]; return r; }
static inline xmm_t x_pmovsxbd(xmm_t a, xmm_t b) { xmm_t r; for (int i = 0; i < 4; i++) r.sd[i] = b.sb[i]; return r; }
static inline xmm_t x_pmovsxwd(xmm_t a, xmm_t b) { xmm_t r; for (int i = 0; i < 4; i++) r.sd[i] = b.sw[i]; return r; }
static inline xmm_t x_pmovsxdq(xmm_t a, xmm_t b) { xmm_t r; r.sq[0] = b.sd[0]; r.sq[1] = b.sd[1]; return r; }
/* desplazamientos */
#define XSH(name, T, n, field, expr) \
static inline xmm_t x_##name(xmm_t a, unsigned c) { xmm_t r; for (int i = 0; i < n; i++) { T x = a.field[i]; r.field[i] = (expr); } return r; }
XSH(psllw, uint16_t, 8, w, c > 15 ? 0 : (uint16_t)(x << c)) XSH(pslld, uint32_t, 4, d, c > 31 ? 0 : x << c) XSH(psllq, uint64_t, 2, q, c > 63 ? 0 : x << c)
XSH(psrlw, uint16_t, 8, w, c > 15 ? 0 : x >> c) XSH(psrld, uint32_t, 4, d, c > 31 ? 0 : x >> c) XSH(psrlq, uint64_t, 2, q, c > 63 ? 0 : x >> c)
XSH(psraw, int16_t, 8, sw, x >> (c > 15 ? 15 : c)) XSH(psrad, int32_t, 4, sd, x >> (c > 31 ? 31 : c))
static inline xmm_t x_pslldq(xmm_t a, unsigned c) { xmm_t r; for (int i = 0; i < 16; i++) r.b[i] = (c > 15 || i < (int)c) ? 0 : a.b[i - c]; return r; }
static inline xmm_t x_psrldq(xmm_t a, unsigned c) { xmm_t r; for (int i = 0; i < 16; i++) r.b[i] = (c > 15 || i + c > 15) ? 0 : a.b[i + c]; return r; }
/* barajados */
static inline xmm_t x_pshufd(xmm_t a, int m) { xmm_t r; for (int i = 0; i < 4; i++) r.d[i] = a.d[(m >> (2*i)) & 3]; return r; }
static inline xmm_t x_pshuflw(xmm_t a, int m) { xmm_t r = a; for (int i = 0; i < 4; i++) r.w[i] = a.w[(m >> (2*i)) & 3]; return r; }
static inline xmm_t x_pshufhw(xmm_t a, int m) { xmm_t r = a; for (int i = 0; i < 4; i++) r.w[4+i] = a.w[4 + ((m >> (2*i)) & 3)]; return r; }
static inline xmm_t x_shufps(xmm_t a, xmm_t b, int m) { xmm_t r; r.d[0] = a.d[m & 3]; r.d[1] = a.d[(m >> 2) & 3]; r.d[2] = b.d[(m >> 4) & 3]; r.d[3] = b.d[(m >> 6) & 3]; return r; }
static inline xmm_t x_shufpd(xmm_t a, xmm_t b, int m) { xmm_t r; r.q[0] = a.q[m & 1]; r.q[1] = b.q[(m >> 1) & 1]; return r; }
static inline xmm_t x_palignr(xmm_t a, xmm_t b, int m) { uint8_t t[32]; memcpy(t, &b, 16); memcpy(t + 16, &a, 16); xmm_t r; for (int i = 0; i < 16; i++) r.b[i] = (i + m < 32) ? t[i + m] : 0; return r; }
static inline xmm_t x_blendps(xmm_t a, xmm_t b, int m) { xmm_t r; for (int i = 0; i < 4; i++) r.d[i] = (m >> i & 1) ? b.d[i] : a.d[i]; return r; }
static inline xmm_t x_pblendw(xmm_t a, xmm_t b, int m) { xmm_t r; for (int i = 0; i < 8; i++) r.w[i] = (m >> i & 1) ? b.w[i] : a.w[i]; return r; }
static inline xmm_t x_roundss(xmm_t a, xmm_t b, int m) { xmm_t r = a; float v = b.f[0]; switch (m & 3) { case 0: v = nearbyintf(v); break; case 1: v = floorf(v); break; case 2: v = ceilf(v); break; default: v = truncf(v); } r.f[0] = v; return r; }
static inline xmm_t x_roundsd(xmm_t a, xmm_t b, int m) { xmm_t r = a; double v = b.fd[0]; switch (m & 3) { case 0: v = nearbyint(v); break; case 1: v = floor(v); break; case 2: v = ceil(v); break; default: v = trunc(v); } r.fd[0] = v; return r; }
static inline uint32_t x_pmovmskb(xmm_t a) { uint32_t m = 0; for (int i = 0; i < 16; i++) m |= (uint32_t)(a.b[i] >> 7) << i; return m; }
static inline uint32_t x_movmskps(xmm_t a) { uint32_t m = 0; for (int i = 0; i < 4; i++) m |= (a.d[i] >> 31) << i; return m; }
static inline uint32_t x_movmskpd(xmm_t a) { return (uint32_t)((a.q[0] >> 63) | ((a.q[1] >> 63) << 1)); }
