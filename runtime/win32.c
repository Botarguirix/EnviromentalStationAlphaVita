/* Capa de Windows para el codigo traducido: KERNEL32 y lo minimo de USER32/SHELL32/ole32 que la CRT de MSVC y
 * Chowdren necesitan. Sobre POSIX + pthread (newlib de VitaSDK en la Vita, glibc en el arnes de PC).
 * Convenio: imp_<DLL>_<funcion>(rcx, rdx, r8, r9, sp); el 5.o argumento y siguientes con ARG(n). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <dirent.h>
#include <sys/stat.h>
#include <pthread.h>
#include <time.h>
#include <sched.h>
#include "esa.h"
#ifdef __vita__
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#endif

/* ------------------------------------------------------------ utilidades */
static pthread_key_t k_teb, k_err;
static pthread_once_t once = PTHREAD_ONCE_INIT;
static void mk(void) { pthread_key_create(&k_teb, NULL); pthread_key_create(&k_err, NULL); }
#ifdef ESA_HOST64
void host64_set_gs(uint32_t teb);
#endif
void x64_set_teb(uint32_t teb) {
    pthread_once(&once, mk); pthread_setspecific(k_teb, (void *)(uintptr_t)teb);
#ifdef ESA_HOST64
    host64_set_gs(teb);
#endif
}
uint32_t x64_teb(void) { pthread_once(&once, mk); return (uint32_t)(uintptr_t)pthread_getspecific(k_teb); }
static void set_err(uint32_t e) { pthread_once(&once, mk); pthread_setspecific(k_err, (void *)(uintptr_t)e); }
static uint32_t get_err(void) { pthread_once(&once, mk); return (uint32_t)(uintptr_t)pthread_getspecific(k_err); }

static uint64_t raw_us(void) {
#ifdef __vita__
    return sceKernelGetProcessTimeWide();
#else
    struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (uint64_t)t.tv_sec * 1000000ull + t.tv_nsec / 1000;
#endif
}
#ifndef __vita__
/* ESA_DET=1 (arnes de PC): reloj simulado en el hilo principal, para que dos ejecuciones den los mismos frames
   (comparar traducciones). Avanza 1 us por consulta, lo que pida Sleep y 16667 us por Present. */
static __thread int det_hilo; static uint64_t det_us = 1;
void esa_det_init(void) { det_hilo = getenv("ESA_DET") != NULL; }
int esa_det_avanza(uint64_t us) { if (!det_hilo) return 0; det_us += us; return 1; }
#endif
uint64_t esa_ticks_us(void) {
#ifndef __vita__
    if (det_hilo) return ++det_us;
#endif
    static uint64_t base; if (!base) base = raw_us() - 1; return raw_us() - base;
}

volatile const char *g_last_imp;
void esa_missing_import(const char *n) {
    g_last_imp = n;
    static char seen[64][64]; static int ns;
    for (int i = 0; i < ns; i++) if (!strcmp(seen[i], n)) return;
    if (ns < 64) { strncpy(seen[ns], n, 63); ns++; }
    esa_log("[aviso] importacion sin implementar: %s (devuelve 0)\n", n);
}

size_t w_len(uint64_t p) { size_t n = 0; while (L16((uint32_t)p + 2 * n)) n++; return n; }
void w_to_utf8(uint64_t p, char *out, size_t n) {
    size_t o = 0;
    for (uint32_t a = (uint32_t)p; ; a += 2) {
        uint32_t c = L16(a);
        if (!c) break;
        if (c >= 0xd800 && c < 0xdc00) { uint32_t c2 = L16(a + 2); c = 0x10000 + ((c - 0xd800) << 10) + (c2 - 0xdc00); a += 2; }
        if (c < 0x80) { if (o + 1 >= n) break; out[o++] = c; }
        else if (c < 0x800) { if (o + 2 >= n) break; out[o++] = 0xc0 | c >> 6; out[o++] = 0x80 | (c & 63); }
        else if (c < 0x10000) { if (o + 3 >= n) break; out[o++] = 0xe0 | c >> 12; out[o++] = 0x80 | (c >> 6 & 63); out[o++] = 0x80 | (c & 63); }
        else { if (o + 4 >= n) break; out[o++] = 0xf0 | c >> 18; out[o++] = 0x80 | (c >> 12 & 63); out[o++] = 0x80 | (c >> 6 & 63); out[o++] = 0x80 | (c & 63); }
    }
    out[o] = 0;
}
void utf8_to_w(const char *s, uint64_t out, size_t nchars) {
    size_t o = 0; const uint8_t *p = (const uint8_t *)s;
    while (*p && o + 1 < nchars) {
        uint32_t c = *p++;
        if (c >= 0xf0) { c = (c & 7) << 18 | (p[0] & 63) << 12 | (p[1] & 63) << 6 | (p[2] & 63); p += 3; }
        else if (c >= 0xe0) { c = (c & 15) << 12 | (p[0] & 63) << 6 | (p[1] & 63); p += 2; }
        else if (c >= 0xc0) { c = (c & 31) << 6 | (p[0] & 63); p += 1; }
        if (c >= 0x10000) { c -= 0x10000; S16((uint32_t)out + 2 * o++, 0xd800 + (c >> 10)); c = 0xdc00 + (c & 0x3ff); }
        S16((uint32_t)out + 2 * o++, c);
    }
    S16((uint32_t)out + 2 * o, 0);
}

/* rutas: el juego usa relativas a su carpeta (Assets.dat, Data\x.arr) y la de partidas de SDL_GetPrefPath */
void esa_path(const char *in, char *out, size_t n) {
    char t[512]; size_t i;
    for (i = 0; in[i] && i < sizeof t - 1; i++) t[i] = in[i] == '\\' ? '/' : in[i];
    t[i] = 0;
    const char *s = t, *base = ESA_DATA;
    if (!strncmp(s, "./", 2)) s += 2;
    if (!strncmp(base, "./", 2)) base += 2;
    if (!strncmp(s, base, strlen(base))) { snprintf(out, n, ESA_DATA "%s", s + strlen(base)); return; }
    if (!strncasecmp(s, "C:/ESA/", 7)) s += 7;            /* carpeta del ejecutable falso */
    if (strstr(s, ESA_DATA) == s || s[0] == '/' || strchr(s, ':')) snprintf(out, n, "%s", s);
    else snprintf(out, n, ESA_DATA "%s", s);
}

/* ------------------------------------------------------------ handles */
enum { H_FREE, H_FILE, H_EVENT, H_SEM, H_THREAD, H_FIND, H_MAP, H_STD, H_TIMER };
typedef struct {
    int kind; int fd; int manual; volatile int signaled; int count, max; pthread_mutex_t m; pthread_cond_t c;
    pthread_t th; uint64_t exitcode; DIR *dir; char pat[256]; char dirname[512];
    /* archivos de solo lectura: bufer de 64 KB y posicion propia. Chowdren lee los .arr/.lar en trozos de pocos
       bytes: con una llamada al sistema por ReadFile, un cambio de sala costaba ~9 s en la Vita [CPU-bound: E/S]. */
    int ro; uint8_t *rb; int64_t rb_off, pos, size; int rb_len;
} handle_t;
#define RBSZ (64 * 1024)
#define NH 1024
static handle_t H[NH];
static pthread_mutex_t hm = PTHREAD_MUTEX_INITIALIZER;
static uint64_t h_new(int kind) {
    pthread_mutex_lock(&hm);
    for (int i = 16; i < NH; i++) if (H[i].kind == H_FREE) {
        memset(&H[i], 0, sizeof H[i]); H[i].kind = kind; H[i].fd = -1;
        pthread_mutex_init(&H[i].m, NULL); pthread_cond_init(&H[i].c, NULL);
        pthread_mutex_unlock(&hm); return (uint64_t)(i * 4 + 0x1000);
    }
    pthread_mutex_unlock(&hm); esa_log("[ERROR] sin handles libres [RAM-bound: tabla llena]\n"); return 0;
}
static handle_t *h_get(uint64_t h) {
    if (h < 0x1000) return NULL;
    uint64_t i = (h - 0x1000) / 4;
    return i < NH && H[i].kind != H_FREE ? &H[i] : NULL;
}
#define STD_IN 0xFFFFFFF6ull
#define STD_OUT 0xFFFFFFF5ull
#define STD_ERR 0xFFFFFFF4ull
#define INVALID 0xFFFFFFFFFFFFFFFFull

/* ------------------------------------------------------------ memoria */
IMP(KERNEL32_GetProcessHeap) { UNUSED; return 0x7000; }
IMP(KERNEL32_HeapAlloc) {
    UNUSED; size_t n = (size_t)r8 ? (size_t)r8 : 1;
    if (n > (64u << 20)) esa_log("[aviso] HeapAlloc de %u MB\n", (unsigned)(n >> 20));
    void *p = (rdx & 8) ? calloc(1, n) : malloc(n);
    if (!p) esa_log("[ERROR] HeapAlloc(%u) fallo [RAM-bound: memoria agotada]\n", (unsigned)n);
    return (uint32_t)(uintptr_t)p;
}
IMP(KERNEL32_HeapFree) { UNUSED; free(PTR(r8)); return 1; }
IMP(KERNEL32_HeapReAlloc) { UNUSED; void *p = realloc(PTR(r8), (size_t)r9 ? (size_t)r9 : 1); return (uint32_t)(uintptr_t)p; }
IMP(KERNEL32_HeapSize) { UNUSED; return 0; }
IMP(KERNEL32_GlobalAlloc) { UNUSED; return (uint32_t)(uintptr_t)calloc(1, (size_t)rdx + 1); }
IMP(KERNEL32_GlobalLock) { UNUSED; return rcx; }
IMP(KERNEL32_GlobalUnlock) { UNUSED; return 1; }
IMP(KERNEL32_LocalFree) { UNUSED; free(PTR(rcx)); return 0; }
IMP(KERNEL32_GlobalMemoryStatusEx) {
    UNUSED; S64((uint32_t)rcx + 8, 512ull << 20); S64((uint32_t)rcx + 16, 256ull << 20);
    S64((uint32_t)rcx + 24, 512ull << 20); S64((uint32_t)rcx + 32, 256ull << 20);
    S64((uint32_t)rcx + 40, 2048ull << 20); S64((uint32_t)rcx + 48, 1024ull << 20); return 1;
}

/* ------------------------------------------------------------ errores, entorno, proceso */
extern volatile uint32_t g_last_disp;
IMP(KERNEL32_ExitProcess) { UNUSED; esa_log("[fin] ExitProcess(%d), ultima llamada indirecta rva 0x%x\n", (int)rcx, g_last_disp - IMG); esa_exit((int)rcx); }
IMP(KERNEL32_GetACP) { UNUSED; return 1252; }
IMP(KERNEL32_InitializeSListHead) { UNUSED; memset(PTR(rcx), 0, 16); return 0; }
IMP(KERNEL32_GetLastError) { UNUSED; return get_err(); }
IMP(KERNEL32_SetLastError) { UNUSED; set_err((uint32_t)rcx); return 0; }
IMP(KERNEL32_SetErrorMode) { UNUSED; return 0; }
IMP(KERNEL32_IsDebuggerPresent) { UNUSED; return 0; }
IMP(KERNEL32_IsProcessorFeaturePresent) {
    UNUSED; uint32_t f = (uint32_t)rcx;
    return f == 10 /* SSE2 */ || f == 6 /* SSE */ || f == 23 /* fastfail: no */ ? (f != 23) : 0;
}
IMP(KERNEL32_GetCurrentProcess) { UNUSED; return INVALID; }
IMP(KERNEL32_GetCurrentThread) { UNUSED; return 0xFFFFFFFFFFFFFFFEull; }
IMP(KERNEL32_GetCurrentProcessId) { UNUSED; return 4242; }
IMP(KERNEL32_GetCurrentThreadId) { UNUSED; return (uint32_t)(uintptr_t)pthread_self() & 0xffff; }
IMP(KERNEL32_SetUnhandledExceptionFilter) { UNUSED; return 0; }
IMP(KERNEL32_UnhandledExceptionFilter) { UNUSED; return 0; }
IMP(KERNEL32_SetConsoleCtrlHandler) { UNUSED; return 1; }
IMP(KERNEL32_AllocConsole) { UNUSED; return 0; }
IMP(KERNEL32_RaiseException) {
    UNUSED; esa_log("[ERROR] RaiseException 0x%x: excepcion de C++ o de la CRT (no soportada todavia)\n", (unsigned)rcx);
    esa_exit(6);
}
IMP(KERNEL32_GetStartupInfoW) { UNUSED; memset(PTR(rcx), 0, 104); S32((uint32_t)rcx, 104); return 0; }
static uint32_t g_cmdA, g_cmdW, g_envW;
IMP(KERNEL32_GetCommandLineA) {
    UNUSED; if (!g_cmdA) { g_cmdA = (uint32_t)(uintptr_t)strdup("\"Environmental Station Alpha.exe\""); }
    return g_cmdA;
}
IMP(KERNEL32_GetCommandLineW) {
    UNUSED; if (!g_cmdW) { g_cmdW = (uint32_t)(uintptr_t)calloc(2, 64); utf8_to_w("\"Environmental Station Alpha.exe\"", g_cmdW, 64); }
    return g_cmdW;
}
IMP(KERNEL32_GetEnvironmentStringsW) { UNUSED; if (!g_envW) g_envW = (uint32_t)(uintptr_t)calloc(2, 4); return g_envW; }
IMP(KERNEL32_FreeEnvironmentStringsW) { UNUSED; return 1; }
IMP(KERNEL32_GetEnvironmentVariableA) { UNUSED; set_err(203); return 0; }
IMP(KERNEL32_SetEnvironmentVariableA) { UNUSED; return 1; }
IMP(KERNEL32_SetEnvironmentVariableW) { UNUSED; return 1; }
static const char *EXEPATH = "C:\\ESA\\Environmental Station Alpha.exe";   /* estilo Windows: Lua busca la ultima barra invertida */
IMP(KERNEL32_GetModuleFileNameW) { UNUSED; utf8_to_w(EXEPATH, r8 ? rdx : 0, (size_t)r8); return strlen(EXEPATH); }
IMP(KERNEL32_GetModuleFileNameA) { UNUSED; snprintf((char *)PTR(rdx), (size_t)r8, "%s", EXEPATH); return strlen(EXEPATH); }
IMP(KERNEL32_GetModuleHandleW) { UNUSED; return rcx ? 0 : IMG; }
IMP(KERNEL32_GetModuleHandleExW) { UNUSED; if (r8) S64((uint32_t)r8, IMG); return 1; }
IMP(KERNEL32_GetSystemInfo) {
    UNUSED; uint32_t p = (uint32_t)rcx; memset(PTR(p), 0, 48);
    S16(p, 9); S32(p + 4, 4096); S64(p + 8, 0x10000); S64(p + 16, 0x7ffeffff); S64(p + 24, 15); S32(p + 32, 4); S32(p + 36, 8664); S32(p + 40, 65536);
    return 0;
}
IMP(KERNEL32_GetUserDefaultUILanguage) { UNUSED; return 0x0409; }
IMP(KERNEL32_VerSetConditionMask) { UNUSED; return rcx; }
IMP(KERNEL32_VerifyVersionInfoW) { UNUSED; return 1; }

/* ------------------------------------------------------------ tiempo */
IMP(KERNEL32_QueryPerformanceCounter) { UNUSED; S64((uint32_t)rcx, esa_ticks_us()); return 1; }
IMP(KERNEL32_QueryPerformanceFrequency) { UNUSED; S64((uint32_t)rcx, 1000000); return 1; }
IMP(KERNEL32_GetTickCount) { UNUSED; return (uint32_t)(esa_ticks_us() / 1000); }
IMP(KERNEL32_GetTickCount64) { UNUSED; return esa_ticks_us() / 1000; }
IMP(KERNEL32_GetSystemTimeAsFileTime) {
    UNUSED; struct timespec t; clock_gettime(CLOCK_REALTIME, &t);
#ifndef __vita__
    if (det_hilo) { t.tv_sec = 1700000000 + det_us / 1000000; t.tv_nsec = det_us % 1000000 * 1000; }
#endif
    S64((uint32_t)rcx, ((uint64_t)t.tv_sec + 11644473600ull) * 10000000ull + t.tv_nsec / 100); return 0;
}
IMP(KERNEL32_Sleep) {
    UNUSED;
#ifdef __vita__
    if (rcx) sceKernelDelayThread((uint32_t)rcx * 1000); else sceKernelDelayThread(0);
#else
    if (esa_det_avanza((uint32_t)rcx * 1000ull)) return 0;
    if (rcx) usleep((uint32_t)rcx * 1000); else sched_yield();
#endif
    return 0;
}
IMP(KERNEL32_SwitchToThread) { UNUSED; sched_yield(); return 1; }
IMP(WINMM_timeBeginPeriod) { UNUSED; return 0; }
IMP(WINMM_timeEndPeriod) { UNUSED; return 0; }

/* ------------------------------------------------------------ archivos */
static uint64_t open_file(const char *in, uint32_t access, uint32_t disp) {
    char p[600]; esa_path(in, p, sizeof p);
    int fl = 0;
    if ((access & 0x40000000) && (access & 0x80000000)) fl = O_RDWR; else if (access & 0x40000000) fl = O_WRONLY; else fl = O_RDONLY;
    switch (disp) { case 1: fl |= O_CREAT | O_EXCL; break; case 2: fl |= O_CREAT | O_TRUNC; break; case 4: fl |= O_CREAT; break; case 5: fl |= O_TRUNC; break; }
    int fd = open(p, fl, 0666);
    esa_log("[archivo] abrir '%s' -> '%s' acceso 0x%x disp %u: %s\n", in, p, access, disp, fd < 0 ? "NO" : "ok");
    if (fd < 0) { set_err(errno == ENOENT ? 2 : (errno == EEXIST ? 80 : 5)); return INVALID; }
    uint64_t h = h_new(H_FILE); handle_t *hf = h_get(h); hf->fd = fd;
    if ((fl & 3) == O_RDONLY) { struct stat st; hf->ro = 1; hf->size = fstat(fd, &st) ? 0 : st.st_size; hf->rb_off = -1; }
    set_err((disp == 4 || disp == 2) ? 0 : 0);
    return h;
}
IMP(KERNEL32_CreateFileW) { UNUSED; char p[512]; w_to_utf8(rcx, p, sizeof p); return open_file(p, (uint32_t)rdx, (uint32_t)ARG(5)); }
IMP(KERNEL32_CreateFileA) { UNUSED; return open_file(GSTR(rcx), (uint32_t)rdx, (uint32_t)ARG(5)); }
IMP(KERNEL32_ReadFile) {
    UNUSED; handle_t *h = h_get(rcx);
    if (!h || h->fd < 0) { set_err(6); return 0; }
    static int iolog = -1; if (iolog < 0) iolog = getenv("ESA_IOLOG") != NULL;
    ssize_t n;
    if (h->ro) {
        uint8_t *dst = PTR(rdx); uint32_t want = (uint32_t)r8; int64_t pos0 = h->pos; n = 0;
        while (want) {
            if (h->rb_off >= 0 && h->pos >= h->rb_off && h->pos < h->rb_off + h->rb_len) {
                uint32_t k = (uint32_t)(h->rb_off + h->rb_len - h->pos); if (k > want) k = want;
                memcpy(dst, h->rb + (h->pos - h->rb_off), k); dst += k; want -= k; h->pos += k; n += k; continue;
            }
            if (h->pos >= h->size) break;
            if (lseek(h->fd, h->pos, SEEK_SET) < 0) { n = n ? n : -1; break; }
            if (want >= RBSZ) {                                   /* lectura grande: directa */
                ssize_t r = read(h->fd, dst, want); if (r <= 0) { if (r < 0 && !n) n = -1; break; }
                dst += r; want -= (uint32_t)r; h->pos += r; n += r; continue;
            }
            if (!h->rb) h->rb = malloc(RBSZ);
            ssize_t r = h->rb ? read(h->fd, h->rb, RBSZ) : -1;
            if (r <= 0) { h->rb_off = -1; if (r < 0 && !n) n = -1; break; }
            h->rb_off = h->pos; h->rb_len = (int)r;
        }
        if (iolog) esa_log("[io] ReadFile fd %d en %lld pide %u lee %d\n", h->fd, (long long)pos0, (unsigned)(uint32_t)r8, (int)n);
    } else {
        n = read(h->fd, PTR(rdx), (size_t)(uint32_t)r8);
        if (iolog) esa_log("[io] ReadFile fd %d pide %u lee %d\n", h->fd, (unsigned)(uint32_t)r8, (int)n);
    }
    if (r9) S32((uint32_t)r9, n < 0 ? 0 : (uint32_t)n);
    return n >= 0;
}
IMP(KERNEL32_WriteFile) {
    UNUSED; ssize_t n;
    if (rcx == STD_OUT || rcx == STD_ERR) { n = (ssize_t)(uint32_t)r8; esa_log("%.*s", (int)n, (const char *)PTR(rdx)); }
    else { handle_t *h = h_get(rcx); if (!h || h->fd < 0) { set_err(6); return 0; } n = write(h->fd, PTR(rdx), (size_t)(uint32_t)r8); }
    if (r9) S32((uint32_t)r9, n < 0 ? 0 : (uint32_t)n);
    return n >= 0;
}
static off_t ro_seek(handle_t *h, int64_t off, int mode) {
    int64_t b = mode == 0 ? 0 : mode == 1 ? h->pos : h->size;
    if (b + off < 0) return -1;
    h->pos = b + off; return (off_t)h->pos;
}
IMP(KERNEL32_SetFilePointerEx) {
    UNUSED; handle_t *h = h_get(rcx); if (!h) { set_err(6); return 0; }
    off_t o = h->ro ? ro_seek(h, (int64_t)rdx, (int)r9) : lseek(h->fd, (off_t)(int64_t)rdx, (int)r9);
    if (getenv("ESA_IOLOG")) esa_log("[io] SetFilePointerEx fd %d %lld modo %d -> %ld\n", h->fd, (long long)(int64_t)rdx, (int)r9, (long)o);
    if (o < 0) { set_err(131); return 0; }
    if (r8) S64((uint32_t)r8, (uint64_t)o);
    return 1;
}
IMP(KERNEL32_SetFilePointer) {
    UNUSED; handle_t *h = h_get(rcx); if (!h) return 0xFFFFFFFF;
    int64_t off = (int32_t)rdx; if (rdx && r8) off = (int64_t)(((uint64_t)L32((uint32_t)r8) << 32) | (uint32_t)rdx);
    off_t o = h->ro ? ro_seek(h, off, (int)r9) : lseek(h->fd, (off_t)off, (int)r9);
    if (r8) S32((uint32_t)r8, (uint32_t)((uint64_t)o >> 32));
    return (uint32_t)o;
}
IMP(KERNEL32_GetFileSizeEx) {
    UNUSED; handle_t *h = h_get(rcx); if (!h) return 0;
    struct stat st; if (fstat(h->fd, &st)) return 0;
    S64((uint32_t)rdx, (uint64_t)st.st_size); return 1;
}
IMP(KERNEL32_GetFileType) { UNUSED; return (rcx == STD_IN || rcx == STD_OUT || rcx == STD_ERR) ? 2 : (h_get(rcx) ? 1 : 0); }
IMP(KERNEL32_GetStdHandle) { UNUSED; return (uint32_t)rcx | 0xFFFFFFFF00000000ull; }
IMP(KERNEL32_SetStdHandle) { UNUSED; return 1; }
IMP(KERNEL32_FlushFileBuffers) { UNUSED; return 1; }
IMP(KERNEL32_SetEndOfFile) {
    UNUSED; handle_t *h = h_get(rcx); if (!h) return 0;
    off_t o = lseek(h->fd, 0, SEEK_CUR); return ftruncate(h->fd, o) == 0;
}
IMP(KERNEL32_CloseHandle) {
    UNUSED; handle_t *h = h_get(rcx);
    if (!h) return 1;
    if (h->kind == H_FILE && h->fd >= 0) close(h->fd);
    if (h->kind == H_FILE) { free(h->rb); h->rb = NULL; }
    if (h->kind == H_FIND && h->dir) closedir(h->dir);
    if (h->kind == H_THREAD) return 1;   /* el hilo sigue; el handle se libera al terminar */
    h->kind = H_FREE; return 1;
}
IMP(KERNEL32_DeleteFileW) { UNUSED; char a[512], p[600]; w_to_utf8(rcx, a, sizeof a); esa_path(a, p, sizeof p); return remove(p) == 0; }
IMP(KERNEL32_CreateDirectoryW) {
    UNUSED; char a[512], p[600]; w_to_utf8(rcx, a, sizeof a); esa_path(a, p, sizeof p);
    if (mkdir(p, 0777) == 0) return 1;
    set_err(errno == EEXIST ? 183 : 3); return 0;
}
static void fill_attr(uint32_t out, struct stat *st) {
    S32(out, S_ISDIR(st->st_mode) ? 0x10 : 0x80);
    uint64_t ft = ((uint64_t)st->st_mtime + 11644473600ull) * 10000000ull;
    S64(out + 4, ft); S64(out + 12, ft); S64(out + 20, ft);
    S32(out + 28, (uint32_t)((uint64_t)st->st_size >> 32)); S32(out + 32, (uint32_t)st->st_size);
}
IMP(KERNEL32_GetFileAttributesExW) {
    UNUSED; char a[512], p[600]; struct stat st; w_to_utf8(rcx, a, sizeof a); esa_path(a, p, sizeof p);
    if (stat(p, &st)) { set_err(2); return 0; }
    fill_attr((uint32_t)r8, &st); return 1;
}
static int find_next(handle_t *h, uint32_t out) {
    struct dirent *e;
    while ((e = readdir(h->dir))) {
        const char *pat = h->pat; const char *n = e->d_name;
        int ok = !strcmp(pat, "*") || !strcmp(pat, "*.*");
        if (!ok && pat[0] == '*') { size_t lp = strlen(pat + 1), ln = strlen(n); ok = ln >= lp && !strcasecmp(n + ln - lp, pat + 1); }
        if (!ok) ok = !strcasecmp(pat, n);
        if (!ok) continue;
        char full[800]; struct stat st; snprintf(full, sizeof full, "%s/%s", h->dirname, n);
        memset(PTR(out), 0, 592);
        if (!stat(full, &st)) fill_attr(out, &st);
        utf8_to_w(n, out + 44, 260);
        return 1;
    }
    return 0;
}
IMP(KERNEL32_FindFirstFileExW) {
    UNUSED; char a[512], p[600]; w_to_utf8(rcx, a, sizeof a); esa_path(a, p, sizeof p);
    char *sl = strrchr(p, '/'); uint64_t hh = h_new(H_FIND); handle_t *h = h_get(hh);
    if (sl) { *sl = 0; snprintf(h->dirname, sizeof h->dirname, "%s", p); snprintf(h->pat, sizeof h->pat, "%s", sl + 1); }
    else { snprintf(h->dirname, sizeof h->dirname, "."); snprintf(h->pat, sizeof h->pat, "%s", p); }
    h->dir = opendir(h->dirname);
    if (!h->dir || !find_next(h, (uint32_t)r8)) { if (h->dir) closedir(h->dir); h->kind = H_FREE; set_err(2); return INVALID; }
    return hh;
}
IMP(KERNEL32_FindNextFileW) { UNUSED; handle_t *h = h_get(rcx); if (!h || !find_next(h, (uint32_t)rdx)) { set_err(18); return 0; } return 1; }
IMP(KERNEL32_FindClose) { UNUSED; handle_t *h = h_get(rcx); if (h) { if (h->dir) closedir(h->dir); h->kind = H_FREE; } return 1; }
IMP(KERNEL32_GetConsoleMode) { UNUSED; return 0; }
IMP(KERNEL32_GetConsoleOutputCP) { UNUSED; return 65001; }
IMP(KERNEL32_WriteConsoleW) { UNUSED; char b[1024]; w_to_utf8(rdx, b, sizeof b); esa_log("%s", b); if (r9) S32((uint32_t)r9, (uint32_t)r8); return 1; }
IMP(KERNEL32_ReadConsoleW) { UNUSED; return 0; }

/* ------------------------------------------------------------ cadenas y locale (solo lo que pide la CRT) */
IMP(KERNEL32_GetCPInfo) { UNUSED; uint32_t p = (uint32_t)rdx; memset(PTR(p), 0, 20); S32(p, (rcx == 65001) ? 4 : 1); S8(p + 4, '?'); return 1; }
IMP(KERNEL32_IsValidCodePage) { UNUSED; return 1; }
IMP(KERNEL32_MultiByteToWideChar) {
    UNUSED; uint32_t src = (uint32_t)r8; int n = (int32_t)r9; uint32_t dst = (uint32_t)ARG(5); int cap = (int32_t)ARG(6);
    int len = n < 0 ? (int)strlen((const char *)PTR(src)) + 1 : n, o = 0;
    for (int i = 0; i < len; ) {
        uint8_t c = L8(src + i); uint32_t u = c; int k = 1;
        if (rcx == 65001 && c >= 0xc0) {
            if (c >= 0xf0) { u = (c & 7) << 18 | (L8(src + i + 1) & 63) << 12 | (L8(src + i + 2) & 63) << 6 | (L8(src + i + 3) & 63); k = 4; }
            else if (c >= 0xe0) { u = (c & 15) << 12 | (L8(src + i + 1) & 63) << 6 | (L8(src + i + 2) & 63); k = 3; }
            else { u = (c & 31) << 6 | (L8(src + i + 1) & 63); k = 2; }
        }
        i += k;
        if (u >= 0x10000) { if (cap) { if (o + 2 > cap) { set_err(122); return 0; } S16(dst + 2 * o, 0xd800 + ((u - 0x10000) >> 10)); S16(dst + 2 * o + 2, 0xdc00 + ((u - 0x10000) & 0x3ff)); } o += 2; }
        else { if (cap) { if (o + 1 > cap) { set_err(122); return 0; } S16(dst + 2 * o, u); } o++; }
    }
    return o;
}
IMP(KERNEL32_WideCharToMultiByte) {
    UNUSED; uint32_t src = (uint32_t)r8; int n = (int32_t)r9; uint32_t dst = (uint32_t)ARG(5); int cap = (int32_t)ARG(6);
    int len = n < 0 ? (int)w_len(src) + 1 : n, o = 0;
    for (int i = 0; i < len; i++) {
        uint32_t u = L16(src + 2 * i); uint8_t b[4]; int k;
        if (u >= 0xd800 && u < 0xdc00 && i + 1 < len) { u = 0x10000 + ((u - 0xd800) << 10) + (L16(src + 2 * i + 2) - 0xdc00); i++; }
        if (rcx != 65001) { b[0] = u < 256 ? u : '?'; k = 1; }
        else if (u < 0x80) { b[0] = u; k = 1; }
        else if (u < 0x800) { b[0] = 0xc0 | u >> 6; b[1] = 0x80 | (u & 63); k = 2; }
        else if (u < 0x10000) { b[0] = 0xe0 | u >> 12; b[1] = 0x80 | (u >> 6 & 63); b[2] = 0x80 | (u & 63); k = 3; }
        else { b[0] = 0xf0 | u >> 18; b[1] = 0x80 | (u >> 12 & 63); b[2] = 0x80 | (u >> 6 & 63); b[3] = 0x80 | (u & 63); k = 4; }
        if (cap) { if (o + k > cap) { set_err(122); return 0; } memcpy(PTR(dst + o), b, k); }
        o += k;
    }
    return o;
}
IMP(KERNEL32_LCMapStringW) {
    UNUSED; uint32_t src = (uint32_t)r8; int n = (int32_t)r9; uint32_t dst = (uint32_t)ARG(5); int cap = (int32_t)ARG(6);
    int len = n < 0 ? (int)w_len(src) + 1 : n;
    if (!cap) return len;
    for (int i = 0; i < len && i < cap; i++) {
        uint16_t c = L16(src + 2 * i);
        if ((rdx & 0x100) && c >= 'A' && c <= 'Z') c += 32;      /* LCMAP_LOWERCASE */
        if ((rdx & 0x200) && c >= 'a' && c <= 'z') c -= 32;      /* LCMAP_UPPERCASE */
        S16(dst + 2 * i, c);
    }
    return len;
}
IMP(KERNEL32_CompareStringW) {
    UNUSED; uint32_t a = (uint32_t)r8; int na = (int32_t)r9; uint32_t b = (uint32_t)ARG(5); int nb = (int32_t)ARG(6);
    if (na < 0) na = (int)w_len(a); if (nb < 0) nb = (int)w_len(b);
    for (int i = 0; i < na && i < nb; i++) { int d = (int)L16(a + 2 * i) - (int)L16(b + 2 * i); if (d) return d < 0 ? 1 : 3; }
    return na == nb ? 2 : (na < nb ? 1 : 3);
}
IMP(KERNEL32_GetStringTypeW) {
    UNUSED; uint32_t src = (uint32_t)rdx; int n = (int32_t)r8; uint32_t out = (uint32_t)r9;
    if (n < 0) n = (int)w_len(src) + 1;
    for (int i = 0; i < n; i++) {
        uint16_t c = L16(src + 2 * i), t = 0;
        if (rcx == 1) {   /* CT_CTYPE1 */
            if (c >= 'A' && c <= 'Z') t |= 0x1 | 0x100; if (c >= 'a' && c <= 'z') t |= 0x2 | 0x100;
            if (c >= '0' && c <= '9') t |= 0x4 | 0x80; if (c == ' ' || (c >= 9 && c <= 13)) t |= 0x8;
            if (c == ' ' || c == 9) t |= 0x40; if (c < 32 || c == 127) t |= 0x20;
            if (c > 32 && c < 127 && !(t & 0x107)) t |= 0x10;
            if ((c >= 'A' && c <= 'F') || (c >= 'a' && c <= 'f')) t |= 0x80;
            if (c >= 0xc0 && c != 0xd7 && c != 0xf7) t |= 0x100 | (c < 0xe0 ? 0x1 : 0x2);
        }
        S16(out + 2 * i, t);
    }
    return 1;
}
IMP(KERNEL32_GetLocaleInfoA) { UNUSED; return 0; }
IMP(KERNEL32_FormatMessageA) { UNUSED; return 0; }
IMP(KERNEL32_FormatMessageW) { UNUSED; return 0; }
IMP(KERNEL32_MulDiv) { UNUSED; return (uint32_t)(int32_t)((int64_t)(int32_t)rcx * (int32_t)rdx / ((int32_t)r8 ? (int32_t)r8 : 1)); }

/* ------------------------------------------------------------ sincronizacion */
/* CRITICAL_SECTION (40 bytes en el juego): en su primer campo guardamos un mutex recursivo nativo */
static pthread_mutex_t csm = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t *cs_get(uint32_t p) {
    uint32_t m = L32(p);
    if (m) return (pthread_mutex_t *)PTR(m);
    pthread_mutex_lock(&csm);
    m = L32(p);
    if (!m) {
        pthread_mutex_t *x = malloc(sizeof *x); pthread_mutexattr_t at; pthread_mutexattr_init(&at);
        pthread_mutexattr_settype(&at, PTHREAD_MUTEX_RECURSIVE); pthread_mutex_init(x, &at);
        m = (uint32_t)(uintptr_t)x; S32(p, m);
    }
    pthread_mutex_unlock(&csm);
    return (pthread_mutex_t *)PTR(m);
}
IMP(KERNEL32_InitializeCriticalSectionAndSpinCount) { UNUSED; memset(PTR(rcx), 0, 40); cs_get((uint32_t)rcx); return 1; }
IMP(KERNEL32_InitializeCriticalSectionEx) { UNUSED; memset(PTR(rcx), 0, 40); cs_get((uint32_t)rcx); return 1; }
IMP(KERNEL32_EnterCriticalSection) { UNUSED; pthread_mutex_lock(cs_get((uint32_t)rcx)); return 0; }
IMP(KERNEL32_TryEnterCriticalSection) { UNUSED; return pthread_mutex_trylock(cs_get((uint32_t)rcx)) == 0; }
IMP(KERNEL32_LeaveCriticalSection) { UNUSED; pthread_mutex_unlock(cs_get((uint32_t)rcx)); return 0; }
IMP(KERNEL32_DeleteCriticalSection) { UNUSED; return 0; }
/* SRWLOCK / CONDITION_VARIABLE (un puntero): mismo truco, mutex no recursivo y cond */
static pthread_mutex_t *srw_get(uint32_t p) {
    uint32_t m = L32(p);
    if (m) return (pthread_mutex_t *)PTR(m);
    pthread_mutex_lock(&csm);
    m = L32(p);
    if (!m) { pthread_mutex_t *x = malloc(sizeof *x); pthread_mutex_init(x, NULL); m = (uint32_t)(uintptr_t)x; S32(p, m); }
    pthread_mutex_unlock(&csm);
    return (pthread_mutex_t *)PTR(m);
}
static pthread_cond_t *cv_get(uint32_t p) {
    uint32_t m = L32(p);
    if (m) return (pthread_cond_t *)PTR(m);
    pthread_mutex_lock(&csm);
    m = L32(p);
    if (!m) { pthread_cond_t *x = malloc(sizeof *x); pthread_cond_init(x, NULL); m = (uint32_t)(uintptr_t)x; S32(p, m); }
    pthread_mutex_unlock(&csm);
    return (pthread_cond_t *)PTR(m);
}
IMP(KERNEL32_AcquireSRWLockExclusive) { UNUSED; pthread_mutex_lock(srw_get((uint32_t)rcx)); return 0; }
IMP(KERNEL32_TryAcquireSRWLockExclusive) { UNUSED; return pthread_mutex_trylock(srw_get((uint32_t)rcx)) == 0; }
IMP(KERNEL32_ReleaseSRWLockExclusive) { UNUSED; pthread_mutex_unlock(srw_get((uint32_t)rcx)); return 0; }
IMP(KERNEL32_SleepConditionVariableSRW) {
    UNUSED; pthread_cond_t *c = cv_get((uint32_t)rcx); pthread_mutex_t *m = srw_get((uint32_t)rdx);
    uint32_t ms = (uint32_t)r8;
    if (ms == 0xFFFFFFFF) { pthread_cond_wait(c, m); return 1; }
    struct timespec t; clock_gettime(CLOCK_REALTIME, &t);
    t.tv_sec += ms / 1000; t.tv_nsec += (ms % 1000) * 1000000; if (t.tv_nsec >= 1000000000) { t.tv_sec++; t.tv_nsec -= 1000000000; }
    if (pthread_cond_timedwait(c, m, &t)) { set_err(1460); return 0; }
    return 1;
}
IMP(KERNEL32_WakeConditionVariable) { UNUSED; pthread_cond_signal(cv_get((uint32_t)rcx)); return 0; }
IMP(KERNEL32_WakeAllConditionVariable) { UNUSED; pthread_cond_broadcast(cv_get((uint32_t)rcx)); return 0; }

IMP(KERNEL32_CreateEventW) { UNUSED; uint64_t h = h_new(H_EVENT); handle_t *e = h_get(h); e->manual = (int)rdx; e->signaled = (int)r8; return h; }
IMP(KERNEL32_CreateEventA) { return imp_KERNEL32_CreateEventW(rcx, rdx, r8, r9, sp); }
IMP(KERNEL32_SetEvent) { UNUSED; handle_t *e = h_get(rcx); if (!e) return 0; pthread_mutex_lock(&e->m); e->signaled = 1; pthread_cond_broadcast(&e->c); pthread_mutex_unlock(&e->m); return 1; }
IMP(KERNEL32_ResetEvent) { UNUSED; handle_t *e = h_get(rcx); if (!e) return 0; e->signaled = 0; return 1; }
IMP(KERNEL32_CreateSemaphoreW) { UNUSED; uint64_t h = h_new(H_SEM); handle_t *e = h_get(h); e->count = (int)rdx; e->max = (int)r8; return h; }
IMP(KERNEL32_ReleaseSemaphore) { UNUSED; handle_t *e = h_get(rcx); if (!e) return 0; pthread_mutex_lock(&e->m); if (r8) S32((uint32_t)r8, e->count); e->count += (int)rdx; pthread_cond_broadcast(&e->c); pthread_mutex_unlock(&e->m); return 1; }
static uint32_t wait_one(uint64_t hh, uint32_t ms) {
    handle_t *e = h_get(hh);
    if (!e) return 0xFFFFFFFF;
    struct timespec t; clock_gettime(CLOCK_REALTIME, &t);
    t.tv_sec += ms / 1000; t.tv_nsec += (ms % 1000) * 1000000; if (t.tv_nsec >= 1000000000) { t.tv_sec++; t.tv_nsec -= 1000000000; }
    pthread_mutex_lock(&e->m);
    for (;;) {
        int ready = e->kind == H_SEM ? e->count > 0 : e->signaled;
        if (ready) {
            if (e->kind == H_SEM) e->count--; else if (e->kind == H_EVENT && !e->manual) e->signaled = 0;
            pthread_mutex_unlock(&e->m); return 0;
        }
        if (ms == 0) break;
        if (ms == 0xFFFFFFFF) pthread_cond_wait(&e->c, &e->m);
        else if (pthread_cond_timedwait(&e->c, &e->m, &t)) break;
    }
    pthread_mutex_unlock(&e->m);
    return 258;   /* WAIT_TIMEOUT */
}
IMP(KERNEL32_WaitForSingleObject) { UNUSED; return wait_one(rcx, (uint32_t)rdx); }
IMP(KERNEL32_WaitForSingleObjectEx) { UNUSED; return wait_one(rcx, (uint32_t)rdx); }

/* ------------------------------------------------------------ hilos */
typedef struct { uint64_t fn, arg; uint64_t h; uint32_t stack; } thr_t;
static void *thr_main(void *p) {
    thr_t t = *(thr_t *)p; free(p);
    void x64_cpu_init_thread(void); x64_cpu_init_thread();
    x64_set_teb(x64_new_teb());
    uint64_t r = x64_dispatch(t.fn)(t.arg, 0, 0, 0, t.stack - 8);
    handle_t *h = h_get(t.h);
    if (h) { pthread_mutex_lock(&h->m); h->exitcode = r; h->signaled = 1; pthread_cond_broadcast(&h->c); pthread_mutex_unlock(&h->m); }
    return NULL;
}
uint32_t esa_new_stack(uint32_t size) {
    uint8_t *s = malloc(size);
    if (!s) { esa_log("[ERROR] sin memoria para una pila de %u [RAM-bound]\n", size); esa_exit(7); }
    return ((uint32_t)(uintptr_t)s + size - 64) & ~15u;
}
IMP(KERNEL32_CreateThread) {
    UNUSED; uint32_t ss = (uint32_t)rdx ? (uint32_t)rdx : (1u << 20);
    thr_t *t = malloc(sizeof *t); t->fn = r8; t->arg = r9; t->h = h_new(H_THREAD); t->stack = esa_new_stack(ss);
    uint32_t tid = ARG(6) ? (uint32_t)ARG(6) : 0;
    handle_t *h = h_get(t->h); h->manual = 1;
    pthread_attr_t at; pthread_attr_init(&at); pthread_attr_setstacksize(&at, 1 << 20);
    pthread_create(&h->th, &at, thr_main, t);
    if (tid) S32(tid, (uint32_t)(t->h & 0xffff));
    return t->h;
}
IMP(KERNEL32_ExitThread) { UNUSED; pthread_exit(NULL); }
IMP(KERNEL32_GetExitCodeThread) { UNUSED; handle_t *h = h_get(rcx); if (!h) return 0; S32((uint32_t)rdx, h->signaled ? (uint32_t)h->exitcode : 259); return 1; }

/* TLS de Windows: tabla por hilo colgada del TEB (+0x1480, como en Windows) */
static int tls_next = 0;
IMP(KERNEL32_TlsAlloc) { UNUSED; return tls_next < 64 ? (uint32_t)tls_next++ : 0xFFFFFFFF; }
IMP(KERNEL32_TlsSetValue) { UNUSED; S64(x64_teb() + 0x1480 + 8 * (uint32_t)rcx, rdx); return 1; }
IMP(KERNEL32_TlsGetValue) { UNUSED; set_err(0); return L64(x64_teb() + 0x1480 + 8 * (uint32_t)rcx); }
IMP(KERNEL32_TlsFree) { UNUSED; return 1; }

/* ------------------------------------------------------------ modulos: LoadLibrary / GetProcAddress */
typedef struct { const char *name; uint64_t handle; } mod_t;
static const mod_t MODS[] = {
    {"kernel32", 0x7100000}, {"d3d9", 0x7200000}, {"dxvk", 0x7200000},
    {"xaudio2_9", 0x7300000},
};
static uint64_t load_lib(const char *n) {
    char b[128]; size_t i; const char *s = strrchr(n, '\\'); s = s ? s + 1 : n;
    for (i = 0; s[i] && s[i] != '.' && i < sizeof b - 1; i++) b[i] = (s[i] >= 'A' && s[i] <= 'Z') ? s[i] + 32 : s[i];
    b[i] = 0;
    for (unsigned k = 0; k < sizeof MODS / sizeof *MODS; k++) if (!strcmp(MODS[k].name, b)) return MODS[k].handle;
    esa_log("[aviso] LoadLibrary(%s): no existe en la Vita, devuelve NULL\n", n);
    set_err(126); return 0;
}
static const char *mod_name(uint64_t h) {
    for (unsigned k = 0; k < sizeof MODS / sizeof *MODS; k++) if (MODS[k].handle == h) return MODS[k].name;
    return "?";
}
IMP(KERNEL32_LoadLibraryW) { UNUSED; char b[256]; w_to_utf8(rcx, b, sizeof b); return load_lib(b); }
IMP(KERNEL32_LoadLibraryExW) { UNUSED; char b[256]; w_to_utf8(rcx, b, sizeof b); return load_lib(b); }
IMP(KERNEL32_LoadLibraryA) { UNUSED; return load_lib(GSTR(rcx)); }
IMP(KERNEL32_LoadLibraryExA) { UNUSED; return load_lib(GSTR(rcx)); }
IMP(KERNEL32_FreeLibrary) { UNUSED; return 1; }
IMP(KERNEL32_GetProcAddress) {
    UNUSED;
    if (rdx < 0x10000) { esa_log("[aviso] GetProcAddress por ordinal %u\n", (unsigned)rdx); return 0; }
    const char *n = GSTR(rdx);
    uint64_t a = esa_native_addr(rcx == (uint64_t)IMG ? "self" : mod_name(rcx), n);
    if (!a) { esa_log("[aviso] GetProcAddress(%s, %s): no implementada, NULL\n", mod_name(rcx), n); set_err(127); }
    return a;
}

/* ------------------------------------------------------------ desenrollado de excepciones: no hay */
IMP(KERNEL32_RtlCaptureContext) { UNUSED; memset(PTR(rcx), 0, 1232); return 0; }
IMP(KERNEL32_RtlLookupFunctionEntry) { UNUSED; return 0; }
IMP(KERNEL32_RtlPcToFileHeader) { UNUSED; S64((uint32_t)rdx, IMG); return IMG; }

/* ------------------------------------------------------------ USER32 minimo */
IMP(USER32_MessageBoxA) { UNUSED; esa_log("[MessageBox] %s: %s\n", rdx ? GSTR(r8) : "", rdx ? GSTR(rdx) : ""); return 1; }
IMP(USER32_GetSystemMetrics) { UNUSED; return rcx == 0 ? 960 : rcx == 1 ? 544 : 0; }
IMP(SHELL32_SHGetFolderPathW) { UNUSED; utf8_to_w(ESA_DATA "save", ARG(5), 260); return 0; }
IMP(SHELL32_CommandLineToArgvW) {
    UNUSED; /* un solo argumento: el ejecutable */
    uint32_t blk = (uint32_t)(uintptr_t)calloc(1, 16 + 2 * 64);
    S64(blk, blk + 16); S64(blk + 8, 0); utf8_to_w("Environmental Station Alpha.exe", blk + 16, 64);
    S32((uint32_t)rdx, 1); return blk;
}
IMP(ole32_CoInitializeEx) { UNUSED; return 0; }
IMP(ole32_CoTaskMemFree) { UNUSED; return 0; }
