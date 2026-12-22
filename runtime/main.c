/* Punto de entrada: carga el .exe del usuario y ejecuta su arranque traducido (CRT de MSVC -> WinMain -> Chowdren). */
#include <stdio.h>
#include <stdlib.h>
#include "esa.h"
#include "platform.h"
#include <pthread.h>
#include <unistd.h>
int x64_load(const char *path);
extern volatile uint32_t g_last_disp, g_ndisp_calls;
extern volatile const char *g_last_imp;
#if defined(X64_PROF) && defined(__vita__)
/* Perfilador por muestreo (build con PROF=1): cada ~1 ms lee la ultima funcion traducida en la que entro el hilo
   principal (FENTER guarda su rva) y cada 3000 muestras escribe las 12 con mas muestras. Es "ultima entrada", no
   tiempo exclusivo exacto: un bucle sin llamadas cuenta para su funcion; uno que llama a otra, para la llamada. */
#include <psp2/kernel/threadmgr.h>
extern cpu_t *g_main_cpu;
#define PH 8192
static uint32_t ph_k[PH], ph_n[PH];
static int prof_thread(SceSize a, void *pp) {
    (void)a; (void)pp; int tot = 0;
    for (;;) {
        sceKernelDelayThread(1000);
        uint32_t f = g_main_cpu ? g_main_cpu->prof : 0;
        unsigned h = (f * 2654435761u) >> 19;
        while (ph_k[h] && ph_k[h] != f) h = (h + 1) & (PH - 1);
        ph_k[h] = f; ph_n[h]++;
        if (++tot < 3000) continue;
        char buf[600]; int o = 0;
        for (int k = 0; k < 12; k++) {
            int b = -1; for (int i = 0; i < PH; i++) if (ph_k[i] && (b < 0 || ph_n[i] > ph_n[b])) b = i;
            if (b < 0 || !ph_n[b]) break;
            o += snprintf(buf + o, sizeof(buf) - o, " %x:%u%%", ph_k[b], ph_n[b] * 100 / tot); ph_n[b] = 0;
        }
        esa_log("[perfil] %.0f s, funciones (rva:%% de muestras):%s\n", esa_ticks_us() / 1e6, buf);
        { static int una; if (++una == 20)   /* nativas falsas: dirección de su función, para resolverla con nm (referencia: esa_log) */
            esa_log("[perfil] esa_log=%p; ffe00a40=%p ffe007c0=%p\n", (void *)esa_log, (void *)esa_native_fn_quiza(0xffe00a40), (void *)esa_native_fn_quiza(0xffe007c0)); }
        memset(ph_k, 0, sizeof(ph_k)); memset(ph_n, 0, sizeof(ph_n)); tot = 0;
    }
    return 0;
}
#endif
static void *watchdog(void *p) {
    (void)p; uint32_t prev = 0;
    for (;;) {
        sleep(5);
        uint32_t n = g_ndisp_calls, l = g_last_disp;
        extern const char *esa_native_name(uint32_t fake);
        esa_log("[vigia] %.0f s: %u llamadas indirectas (+%u), ultima rva 0x%x%s%s, ultima importacion %s\n",
                (esa_ticks_us()) / 1e6, n, n - prev, l >= IMG && l < IMG + 0x900000 ? l - IMG : l,
                l >= NATFAKE ? " = nativa " : "", l >= NATFAKE ? esa_native_name(l) : "", g_last_imp ? (const char *)g_last_imp : "-");
        prev = n;
    }
    return NULL;
}
extern uint32_t g_tls_cb;
static uint32_t g_entry;
#if defined(X64_TRACE) || defined(ESA_HOST64)
uint32_t g_trace[256]; unsigned g_trace_i;
static void dump_trace(void) {
    char b[2048]; int o = 0;
    for (unsigned k = 64; k > 0; k--) o += snprintf(b + o, sizeof b - o, "%x ", g_trace[(g_trace_i - k) & 255]);
    esa_log("[traza] ultimas 64 funciones: %s\n", b);
}
#else
static void dump_trace(void) {}
#endif
#ifndef __vita__
#include <execinfo.h>
#endif
__attribute__((noreturn)) void esa_exit(int code) {
    dump_trace();
#ifndef __vita__
    if (code) { void *bt[48]; int n = backtrace(bt, 48); backtrace_symbols_fd(bt, n, 2); }
#endif
    esa_log("[fin] salida con codigo %d tras %.1f s\n", code, esa_ticks_us() / 1e6);
    exit(code);
}
#ifndef __vita__
#include <signal.h>
#include <execinfo.h>
static void on_segv(int sig, siginfo_t *si, void *ctx) {
    (void)ctx; void *bt[48]; int n = backtrace(bt, 48);
    esa_log("[CRASH] senal %d en direccion %p; ultima llamada indirecta rva 0x%x\n", sig, si->si_addr, g_last_disp - IMG);
    backtrace_symbols_fd(bt, n, 2);
    dump_trace();
    _exit(11);
}
#endif
int main(int argc, char **argv) {
    (void)argc; (void)argv;
#ifndef __vita__
    { struct sigaction sa = {0}; sa.sa_sigaction = on_segv; sa.sa_flags = SA_SIGINFO; sigaction(SIGSEGV, &sa, 0); sigaction(SIGBUS, &sa, 0); sigaction(SIGFPE, &sa, 0); sigaction(SIGILL, &sa, 0); }
#endif
#ifndef __vita__
    void esa_det_init(void); esa_det_init();
#endif
#ifdef ESA_HOST64
    void host64_early(void); host64_early();
#endif
    esa_log("[inicio] ESA Vita, runtime nativo + codigo traducido\n");
    void x64_cpu_init_thread(void); x64_cpu_init_thread();
    if (x64_load(ESA_DATA "Environmental Station Alpha.exe")) esa_exit(1);
#ifdef ESA_HOST64
    void host64_init(void); host64_init();
#endif
    { pthread_t w; pthread_create(&w, NULL, watchdog, NULL); }
#if defined(X64_PROF) && defined(__vita__)
    { SceUID t = sceKernelCreateThread("esa_perfil", prof_thread, 0x10000100 - 10, 0x4000, 0, 0x80000, NULL); if (t >= 0) sceKernelStartThread(t, 0, NULL);
      esa_log("[perfil] perfilador por muestreo activo (nucleo 3)\n"); }
#endif
    x64_set_teb(x64_new_teb());
    uint32_t stack = esa_new_stack(8u << 20);
    S64(x64_teb() + 0x08, stack); S64(x64_teb() + 0x10, stack - (8u << 20) + 64);
    /* callbacks TLS (DLL_PROCESS_ATTACH) */
    if (g_tls_cb) for (uint32_t p = g_tls_cb; L64(p); p += 8) x64_dispatch(L64(p))(IMG, 1, 0, 0, stack - 8);
    g_entry = L32(IMG + L32(IMG + 0x3c) + 24 + 16);
    esa_log("[inicio] entrada en rva 0x%x\n", g_entry);
    uint64_t r = x64_dispatch(IMG + g_entry)(IMG, 0, 0, 0, stack - 8);
    esa_log("[fin] la entrada devolvio %llu\n", (unsigned long long)r);
    esa_exit((int)r);
}
