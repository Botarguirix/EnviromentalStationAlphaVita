/* Cargador y runtime del codigo traducido (x64c.py). Comun a la Vita y al arnes de PC (gcc -m32).
 * Lee el .exe del usuario (su copia de Steam), copia las secciones a g_image, aplica las reubicaciones
 * DIR64, prepara el TEB/TLS falso y llama al punto de entrada traducido. No contiene nada del juego. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include "x64rt.h"
#include "esa.h"

#define IMG_MAX (0x900000u)
uint8_t g_image[IMG_MAX] __attribute__((aligned(4096)));
#ifndef __vita__
__thread cpu_t t_cpu = { .mxcsr = 0x1f80 };
#endif
cpu_t *g_main_cpu;   /* el del primer hilo (el principal del juego): lo muestrea el perfilador */
void x64_cpu_init_thread(void) {
#ifdef __vita__
    g_cpu = calloc(1, sizeof(cpu_t));
    if (!g_main_cpu) g_main_cpu = g_cpu;
    /* la Vita arranca con FZ y DN en el FPSCR: x86 conserva denormales y NaN (VitaComun 09) */
    uint32_t f; __asm__ volatile("vmrs %0, fpscr" : "=r"(f)); f &= ~((1u << 24) | (1u << 25)); __asm__ volatile("vmsr fpscr, %0" :: "r"(f));
#endif
    g_mxcsr = 0x1f80;
}
const uint64_t IMAGE_BASE = 0x140000000ull;
uint32_t g_imgsize;
uint32_t g_tls_index_rva, g_tls_start, g_tls_end, g_tls_zero, g_tls_cb;
static uint32_t g_iat_lo, g_iat_hi;

extern const disp_t g_disp[];
extern const unsigned g_ndisp;
extern const imp_t g_imps[];
extern const unsigned g_nimps;

static FILE *g_log;
void esa_log(const char *fmt, ...) {
    va_list ap;
    if (!g_log) { g_log = fopen(ESA_DATA "esa_log.txt", "w"); if (g_log) setvbuf(g_log, NULL, _IOLBF, 0); }
    va_start(ap, fmt); if (g_log) { vfprintf(g_log, fmt, ap); fflush(g_log); } va_end(ap);
    va_start(ap, fmt); vfprintf(stderr, fmt, ap); va_end(ap);
}

__attribute__((noreturn)) void x64_trap(uint32_t rva) {
    esa_log("[TRAP] codigo sin traducir o inalcanzable en rva 0x%x (0x%llx)\n", rva, (unsigned long long)(IMAGE_BASE + rva));
    esa_exit(3);
}

/* direcciones falsas de la IAT: 0xFFF00000 + 16*i. Un juego nunca las ve como datos validos. */
#define IMPFAKE 0xFFF00000u
static fn_t imp_fn(unsigned i) { return g_imps[i].fn; }

#ifdef ESA_HOST64
fn_t host64_thunk_fn(uint64_t a);
static __thread uint32_t t_nat;
static uint64_t natcall(uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint32_t sp) { return host64_call_native(t_nat, a, b, c, d, sp); }
#endif
volatile uint32_t g_last_disp; volatile uint32_t g_ndisp_calls;
fn_t x64_dispatch(uint64_t target) {
    uint32_t t = (uint32_t)target;
    g_last_disp = t; g_ndisp_calls++;
#if defined(X64_PROF) && defined(__vita__)
    if (t >= NATFAKE && t < IMPFAKE) g_cpu->prof = t;   /* perfil: tiempo en un metodo COM nativo (D3D9, XAudio2) */
#endif
    if (t >= NATFAKE && t < IMPFAKE) return esa_native_fn(t);
#ifdef ESA_HOST64
    { fn_t th = host64_thunk_fn(t); if (th) return th; }
    if (g_native_all && t >= IMG && t < IMG + g_imgsize) { t_nat = t - IMG; return natcall; }
#endif
    if (t >= IMPFAKE) {
        unsigned i = (t - IMPFAKE) >> 4;
        if (i < g_nimps && imp_fn(i)) return imp_fn(i);
        esa_log("[TRAP] importacion sin implementar: %s\n", i < g_nimps ? g_imps[i].name : "?");
        esa_exit(4);
    }
    uint32_t rva = t - IMG;
    /* cache directa por hilo (llamadas virtuales de Chowdren): un acierto evita la busqueda binaria; por hilo, sin carreras */
    struct dce { uint32_t rva; fn_t fn; } *cache = g_cpu->dcache;
    if (!cache) cache = g_cpu->dcache = calloc(4096, sizeof *cache);
    unsigned h = (rva >> 2) & 4095;
    if (cache[h].rva == rva && cache[h].fn) return cache[h].fn;
    unsigned lo = 0, hi = g_ndisp;
    while (lo < hi) {
        unsigned m = (lo + hi) >> 1;
        if (g_disp[m].rva < rva) lo = m + 1; else hi = m;
    }
    if (lo < g_ndisp && g_disp[lo].rva == rva) { cache[h].fn = g_disp[lo].fn; cache[h].rva = rva; return g_disp[lo].fn; }
    esa_log("[TRAP] llamada indirecta a destino desconocido 0x%llx (rva 0x%x)\n", (unsigned long long)target, rva);
    esa_exit(5);
}

const char *x64_impname(uint32_t slot) {
    for (unsigned i = 0; i < g_nimps; i++) if (g_imps[i].slot == slot) return g_imps[i].name;
    return "?";
}

void x64_div128(uint64_t hi, uint64_t lo, uint64_t d, uint64_t *q, uint64_t *r) {
    /* division larga bit a bit (rara: solo si el dividendo no cabe en 64 bits) */
    uint64_t qq = 0;
    for (int i = 0; i < 64; i++) {
        int top = (int)(hi >> 63);
        hi = (hi << 1) | (lo >> 63); lo <<= 1; qq <<= 1;
        if (top || hi >= d) { hi -= d; qq |= 1; }
    }
    *q = qq; *r = hi;
}

void CPUID(uint64_t *a, uint64_t *b, uint64_t *c, uint64_t *d) {
    uint32_t leaf = (uint32_t)*a;
    /* "GenuineIntel", familia 6, solo SSE/SSE2 (sin SSE3+, AVX ni FMA: el codigo elige las rutas simples) */
    if (leaf == 0) { *a = 1; *b = 0x756e6547; *d = 0x49656e69; *c = 0x6c65746e; return; }
    if (leaf == 1) { *a = 0x000306c3; *b = 0; *c = 0; *d = (1u << 0) | (1u << 4) | (1u << 8) | (1u << 15) | (1u << 23) | (1u << 25) | (1u << 26); return; }
    *a = *b = *c = *d = 0;
}

uint64_t RDTSC(void) { return esa_ticks_us() * 1000ull; }

static uint16_t rd16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static uint32_t rd32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

/* TEB/PEB falsos: gs:0x30 = TEB, gs:0x58 = ThreadLocalStoragePointer, gs:0x60 = PEB */
uint32_t x64_new_teb(void) {
    uint8_t *teb = calloc(1, 0x2000);
    uint8_t *tlsarr = calloc(1, 64 * 8);
    uint32_t tsz = g_tls_end - g_tls_start;
    uint8_t *blk = calloc(1, tsz + g_tls_zero + 16);
    if (tsz) memcpy(blk, PTR(g_tls_start), tsz);
    uint32_t idx = g_tls_index_rva ? L32(IMG + g_tls_index_rva) : 0;
    S64((uint32_t)(uintptr_t)tlsarr + 8 * idx, (uint32_t)(uintptr_t)blk);
    static uint8_t *peb;
    if (!peb) {
        peb = calloc(1, 0x1000);
        uint8_t *pp = calloc(1, 0x1000);                       /* RTL_USER_PROCESS_PARAMETERS vacio */
        S64((uint32_t)(uintptr_t)peb + 0x20, (uint32_t)(uintptr_t)pp);
        S64((uint32_t)(uintptr_t)peb + 0x10, IMG);              /* ImageBaseAddress */
        S32((uint32_t)(uintptr_t)peb + 0xb8, 4);                /* NumberOfProcessors */
    }
    S64((uint32_t)(uintptr_t)teb + 0x30, (uint32_t)(uintptr_t)teb);
    S64((uint32_t)(uintptr_t)teb + 0x58, (uint32_t)(uintptr_t)tlsarr);
    S64((uint32_t)(uintptr_t)teb + 0x60, (uint32_t)(uintptr_t)peb);
    S64((uint32_t)(uintptr_t)teb + 0x08, 0);      /* StackBase/Limit: se rellenan al crear el hilo */
    return (uint32_t)(uintptr_t)teb;
}

int x64_load(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) { esa_log("[ERROR] no se pudo abrir %s [RAM-bound: no; falta el archivo del usuario]\n", path); return -1; }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *d = malloc(n);
    if (!d || fread(d, 1, n, f) != (size_t)n) { esa_log("[ERROR] lectura de %s fallida [RAM-bound]\n", path); return -1; }
    fclose(f);
    uint32_t pe = rd32(d + 0x3c);
    unsigned nsec = rd16(d + pe + 6), so = rd16(d + pe + 20);
    const uint8_t *opt = d + pe + 24;
    g_imgsize = rd32(opt + 56);
    if (g_imgsize > IMG_MAX) { esa_log("[ERROR] imagen de %u bytes > %u: otra build del juego\n", g_imgsize, IMG_MAX); return -1; }
    memset(g_image, 0, g_imgsize);
    memcpy(g_image, d, rd32(opt + 60));                      /* cabeceras */
    for (unsigned i = 0; i < nsec; i++) {
        const uint8_t *s = opt + so + 40 * i;
        uint32_t vs = rd32(s + 8), va = rd32(s + 12), rs = rd32(s + 16), ra = rd32(s + 20);
        memcpy(g_image + va, d + ra, rs < vs || !vs ? rs : vs);
    }
    /* reubicaciones DIR64: valor - base + g_image (cabe en 32 bits) */
    uint32_t rrva = rd32(opt + 112 + 5 * 8), rsz = rd32(opt + 112 + 5 * 8 + 4), o = 0, cnt = 0;
    int64_t delta = (int64_t)IMG - (int64_t)IMAGE_BASE;
    while (o < rsz) {
        uint32_t pg = rd32(g_image + rrva + o), bs = rd32(g_image + rrva + o + 4);
        if (bs < 8) break;
        for (uint32_t k = 0; k < (bs - 8) / 2; k++) {
            uint16_t e = rd16(g_image + rrva + o + 8 + 2 * k);
            if (e >> 12 == 10) { uint32_t a = IMG + pg + (e & 0xfff); S64(a, L64(a) + (uint64_t)delta); cnt++; }
        }
        o += bs;
    }
    /* IAT: direcciones falsas que x64_dispatch convierte en imp_*() */
    for (unsigned i = 0; i < g_nimps; i++) S64(IMG + g_imps[i].slot, IMPFAKE + 16 * i);
    /* TLS */
    uint32_t trva = rd32(opt + 112 + 9 * 8);
    if (trva) {
        uint32_t t = IMG + trva;                              /* campos ya reubicados: direcciones de la Vita */
        g_tls_start = (uint32_t)L64(t); g_tls_end = (uint32_t)L64(t + 8);
        g_tls_index_rva = (uint32_t)L64(t + 16) - IMG; g_tls_cb = (uint32_t)L64(t + 24);
        g_tls_zero = L32(t + 32);
        S32(IMG + g_tls_index_rva, 0);
    }
    free(d);
    esa_log("[carga] imagen %u bytes en %p, %u reubicaciones, %u importaciones, %u funciones traducidas\n",
            g_imgsize, (void *)g_image, cnt, g_nimps, g_ndisp);
    return 0;
}
