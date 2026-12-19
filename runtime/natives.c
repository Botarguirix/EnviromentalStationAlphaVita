/* Funciones nativas que el juego pide por nombre (GetProcAddress) y vtables de objetos COM falsos.
 * Direccion falsa: NATFAKE + 16*i; x64_dispatch la convierte en la funcion nativa. */
#include <string.h>
#include <stdlib.h>
#include "esa.h"
#define MAXN 2048
static struct { const char *mod, *name; fn_t fn; } N[MAXN];
static int nn;
#ifdef ESA_HOST64
uint64_t host64_thunk_addr(fn_t f);
#endif
static uint32_t reg(const char *mod, const char *name, fn_t fn) {
    if (nn >= MAXN) { esa_log("[ERROR] tabla de nativas llena\n"); esa_exit(8); }
    N[nn].mod = mod; N[nn].name = name; N[nn].fn = fn;
#ifdef ESA_HOST64
    nn++; return (uint32_t)host64_thunk_addr(fn);
#else
    return NATFAKE + 16 * nn++;
#endif
}
extern uint64_t nat_Direct3DCreate9(uint64_t, uint64_t, uint64_t, uint64_t, uint32_t) __attribute__((weak));
extern uint64_t nat_XAudio2Create(uint64_t, uint64_t, uint64_t, uint64_t, uint32_t) __attribute__((weak));
extern uint64_t nat_XInputGetState(uint64_t, uint64_t, uint64_t, uint64_t, uint32_t) __attribute__((weak));
extern uint64_t nat_XInputSetState(uint64_t, uint64_t, uint64_t, uint64_t, uint32_t) __attribute__((weak));
extern uint64_t nat_XInputGetCapabilities(uint64_t, uint64_t, uint64_t, uint64_t, uint32_t) __attribute__((weak));
uint64_t esa_native_addr(const char *mod, const char *name) {
    for (int i = 0; i < nn; i++) if (N[i].name && !strcmp(N[i].name, name) && !strcmp(N[i].mod, mod)) return reg(mod, name, N[i].fn);
    fn_t f = 0;
    if (!strcmp(mod, "d3d9") && !strcmp(name, "Direct3DCreate9")) f = nat_Direct3DCreate9;
    if (!strncmp(mod, "xaudio2", 7) && !strcmp(name, "XAudio2Create")) f = nat_XAudio2Create;
    if (!strncmp(mod, "xinput", 6) && !strcmp(name, "XInputGetState")) f = nat_XInputGetState;
    if (!strncmp(mod, "xinput", 6) && !strcmp(name, "XInputSetState")) f = nat_XInputSetState;
    if (!strncmp(mod, "xinput", 6) && !strcmp(name, "XInputGetCapabilities")) f = nat_XInputGetCapabilities;
    if (!f) return 0;
    return reg(mod, name, f);
}
const char *esa_native_name(uint32_t fake) {
    unsigned i = (fake - NATFAKE) >> 4;
    return i < (unsigned)nn && N[i].name ? (N[i].name[0] ? N[i].name : "metodo COM") : "?";
}
fn_t esa_native_fn_quiza(uint32_t fake) { unsigned i = (fake - NATFAKE) >> 4; return i < (unsigned)nn ? N[i].fn : 0; }
fn_t esa_native_fn(uint32_t fake) {
    unsigned i = (fake - NATFAKE) >> 4;
    if (i < (unsigned)nn) return N[i].fn;
    esa_log("[TRAP] nativa falsa desconocida 0x%x\n", fake); esa_exit(9);
}
uint64_t esa_make_vtbl(const fn_t *fns, int n) {
    uint32_t v = (uint32_t)(uintptr_t)calloc(n, 8);
    for (int i = 0; i < n; i++) S64(v + 8 * i, fns[i] ? reg("com", "", fns[i]) : 0);
    return v;
}
