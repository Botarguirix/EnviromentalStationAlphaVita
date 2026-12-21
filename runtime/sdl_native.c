/* Las 66 funciones de SDL 2.31 que usa Chowdren, nativas (tools/sdlused.py). Sustituyen a las traducidas:
 * x64c.py llama a SDLN_<nombre> en lugar de F_<rva>. Estructuras con la disposicion de 64 bits del juego. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include "esa.h"
#include "platform.h"

int steam_local_es(const char *lib); uint32_t steam_local_handle(void); uint64_t steam_local_func(const char *n);
#define SDLN(name) uint64_t SDLN_##name(uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, uint32_t sp)
#include <stdlib.h>
#define ILOG(n) do { static int c_; if (getenv("ESA_SDLLOG") && c_++ < 6) esa_log("[sdl] %s(0x%llx, %lld)\n", n, (unsigned long long)rcx, (long long)rdx); } while (0)

static uint32_t g_window, g_controller, g_joystick;
static int mando_modo(void);
static int g_added_sent;
static const char *EMPTY = "";

static uint32_t gstr_dup(const char *s) { return (uint32_t)(uintptr_t)strdup(s); }

SDLN(SDL_Init) { UNUSED; esa_log("[sdl] SDL_Init(0x%x)\n", (unsigned)rcx); plat_init(); return 0; }
SDLN(SDL_InitSubSystem) { UNUSED; return 0; }
SDLN(SDL_Quit) { UNUSED; esa_log("[sdl] SDL_Quit\n"); return 0; }
SDLN(SDL_SetMainReady) { UNUSED; return 0; }
SDLN(SDL_SetHint) { UNUSED; return 1; }
SDLN(SDL_SetHintWithPriority) { UNUSED; return 1; }
SDLN(SDL_GetHint) { UNUSED; return 0; }
SDLN(SDL_GetHintBoolean) { UNUSED; return (uint32_t)rdx; }
SDLN(SDL_GetError) { UNUSED; return (uint32_t)(uintptr_t)EMPTY; }
SDLN(SDL_LogSetAllPriority) { UNUSED; return 0; }
SDLN(SDL_LogSetOutputFunction) { UNUSED; return 0; }
SDLN(SDL_ShowSimpleMessageBox) { UNUSED; esa_log("[sdl] MessageBox: %s / %s\n", rdx ? GSTR(rdx) : "", r8 ? GSTR(r8) : ""); return 0; }
SDLN(SDL_EventState) { UNUSED; return 1; }
SDLN(SDL_ShowCursor) { UNUSED; return 0; }
SDLN(SDL_StopTextInput) { UNUSED; return 0; }
SDLN(SDL_IsTextInputActive) { UNUSED; return 0; }
SDLN(SDL_GetModState) { UNUSED; return 0; }
SDLN(SDL_GetMouseFocus) { UNUSED; return 0; }
SDLN(SDL_GetMouseState) { UNUSED; if (rcx) S32((uint32_t)rcx, 0); if (rdx) S32((uint32_t)rdx, 0); return 0; }

/* ---- ventana: una sola, 960x544, pantalla completa */
SDLN(SDL_CreateWindow) {
    UNUSED;
    { extern void vorbis_esperar_todo(void); vorbis_esperar_todo(); }   /* sonidos decodificados en paralelo: listos antes de jugar */
    esa_log("[sdl] SDL_CreateWindow('%s', %d x %d, flags 0x%x)\n", rcx ? GSTR(rcx) : "", (int)r9, (int)ARG(5), (unsigned)ARG(6));
    if (!g_window) g_window = (uint32_t)(uintptr_t)calloc(1, 256);
    return g_window;
}
SDLN(SDL_GetWindowSize) { UNUSED; if (rdx) S32((uint32_t)rdx, PLAT_W); if (r8) S32((uint32_t)r8, PLAT_H); return 0; }
SDLN(SDL_SetWindowSize) { UNUSED; return 0; }
SDLN(SDL_SetWindowPosition) { UNUSED; return 0; }
SDLN(SDL_SetWindowFullscreen) { UNUSED; return 0; }
SDLN(SDL_GetWindowFlags) { UNUSED; return 0x1 | 0x4 | 0x200 | 0x400; }   /* FULLSCREEN | SHOWN | INPUT_FOCUS | MOUSE_FOCUS */
SDLN(SDL_GetWindowID) { UNUSED; return 1; }
SDLN(SDL_GetWindowDisplayIndex) { UNUSED; return 0; }
SDLN(SDL_GetDisplayBounds) { UNUSED; uint32_t r = (uint32_t)rdx; S32(r, 0); S32(r + 4, 0); S32(r + 8, PLAT_W); S32(r + 12, PLAT_H); return 0; }
SDLN(SDL_GetCurrentDisplayMode) {
    UNUSED; uint32_t m = (uint32_t)rdx;
    S32(m, 0x16362004 /* ARGB8888 */); S32(m + 4, PLAT_W); S32(m + 8, PLAT_H); S32(m + 12, 60); S64(m + 16, 0); return 0;
}
SDLN(SDL_GetWindowWMInfo) {
    UNUSED; uint32_t i = (uint32_t)rdx;
    /* version (3 bytes) + subsystem (u32 en +4) + union: HWND en +8, HDC +16, HINSTANCE +24 */
    S32(i + 4, 1 /* SDL_SYSWM_WINDOWS */); S64(i + 8, 0x0B0B0000); S64(i + 16, 0x0D0C0000); S64(i + 24, IMG);
    return 1;
}
SDLN(SDL_Direct3D9GetAdapterIndex) { UNUSED; return 0; }

/* ---- archivos */
SDLN(SDL_GetPrefPath) {
    UNUSED; char p[256]; snprintf(p, sizeof p, ESA_DATA "save/"); mkdir(ESA_DATA "save", 0777);
    esa_log("[sdl] GetPrefPath(%s, %s) -> %s\n", rcx ? GSTR(rcx) : "", rdx ? GSTR(rdx) : "", p);
    return gstr_dup(p);
}
SDLN(SDL_RWFromFile) { UNUSED; return 0; }     /* solo gamecontrollerdb*.txt: sin mapeos, el mando es fijo */
SDLN(SDL_GameControllerAddMappingsFromRW) { UNUSED; return 0; }
SDLN(SDL_LoadFile) {
    UNUSED; char p[600]; esa_path(GSTR(rcx), p, sizeof p);
    FILE *f = fopen(p, "rb"); if (!f) return 0;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    char *b = malloc(n + 1); size_t k = fread(b, 1, n, f); fclose(f); b[k] = 0;
    if (rdx) S64((uint32_t)rdx, k);
    return (uint32_t)(uintptr_t)b;
}
SDLN(SDL_free) { UNUSED; free(PTR(rcx)); return 0; }
SDLN(SDL_LoadObject) {
    UNUSED; const char *n = GSTR(rcx);
    if (steam_local_es(n)) { esa_log("[sdl] LoadObject(%s): Steam local (logros locales)\n", n); return steam_local_handle(); }
    esa_log("[sdl] LoadObject(%s): no disponible en la Vita\n", n);
    return 0;
}
SDLN(SDL_LoadFunction) { UNUSED; return (uint32_t)rcx == steam_local_handle() ? steam_local_func(GSTR(rdx)) : 0; }

/* ---- utilidades de cadena */
SDLN(SDL_strlen) { UNUSED; return strlen(GSTR(rcx)); }
SDLN(SDL_strcmp) { UNUSED; return (uint32_t)strcmp(GSTR(rcx), GSTR(rdx)); }
SDLN(SDL_strstr) { UNUSED; const char *r = strstr(GSTR(rcx), GSTR(rdx)); return r ? (uint32_t)(uintptr_t)r : 0; }
SDLN(SDL_strtol) { UNUSED; char *e; long v = strtol(GSTR(rcx), &e, (int)r8); if (rdx) S64((uint32_t)rdx, (uint32_t)(uintptr_t)e); return (uint64_t)(int64_t)v; }
SDLN(SDL_memcpy) { UNUSED; memcpy(PTR(rcx), PTR(rdx), (size_t)r8); return rcx; }
SDLN(SDL_wcslen) { UNUSED; return w_len(rcx); }
SDLN(SDL_iconv_string) {
    UNUSED; /* (tocode, fromcode, buf, len): Chowdren convierte UTF-8 <-> UTF-16 en rutas; solo esas dos */
    const char *to = GSTR(rcx), *from = GSTR(rdx); uint32_t in = (uint32_t)r8; uint32_t len = (uint32_t)r9;
    if (!strncmp(from, "UTF-8", 5) && (strstr(to, "UTF-16") || strstr(to, "UCS-2") || strstr(to, "WCHAR"))) {
        char *tmp = malloc(len + 1); memcpy(tmp, PTR(in), len); tmp[len] = 0;
        uint32_t out = (uint32_t)(uintptr_t)calloc(2, len + 2); utf8_to_w(tmp, out, len + 1); free(tmp); return out;
    }
    if ((strstr(from, "UTF-16") || strstr(from, "UCS-2") || strstr(from, "WCHAR")) && !strncmp(to, "UTF-8", 5)) {
        uint32_t out = (uint32_t)(uintptr_t)calloc(1, len * 2 + 4);
        uint16_t *t = calloc(2, len / 2 + 2); memcpy(t, PTR(in), len);
        w_to_utf8((uint32_t)(uintptr_t)t, (char *)PTR(out), len * 2 + 4); free(t); return out;
    }
    esa_log("[aviso] SDL_iconv_string %s -> %s sin soporte\n", from, to);
    uint32_t out = (uint32_t)(uintptr_t)calloc(1, len + 4); memcpy(PTR(out), PTR(in), len); return out;
}

/* ---- mando: un GameController fijo (los botones de la Vita) */
SDLN(SDL_NumJoysticks) { UNUSED; ILOG("SDL_NumJoysticks"); return 1; }
SDLN(SDL_IsGameController) { UNUSED; ILOG("SDL_IsGameController"); return rcx == 0; }
SDLN(SDL_GameControllerOpen) { UNUSED; ILOG("SDL_GameControllerOpen"); if (!g_controller) g_controller = (uint32_t)(uintptr_t)calloc(1, 64); return g_controller; }
SDLN(SDL_GameControllerClose) { UNUSED; return 0; }
SDLN(SDL_GameControllerName) { UNUSED; return (uint32_t)(uintptr_t)"PS Vita"; }
SDLN(SDL_GameControllerGetJoystick) { UNUSED; ILOG("SDL_GameControllerGetJoystick"); if (!g_joystick) g_joystick = (uint32_t)(uintptr_t)calloc(1, 64); return g_joystick; }
SDLN(SDL_GameControllerGetButton) {
    UNUSED; ILOG("SDL_GameControllerGetButton"); int v = (mando_modo() & 4) ? 0 : plat_button((int)rdx);
    { static uint32_t vistos; int b = (int)rdx & 31; if (!(vistos & (1u << b))) { vistos |= 1u << b; esa_log("[mando] el juego consulta el boton SDL %d\n", (int)rdx); } }
    static int c; if (v && getenv("ESA_SDLLOG") && c++ < 10) esa_log("[sdl] boton %d pulsado\n", (int)rdx);
    return v;
}
SDLN(SDL_GameControllerGetAxis) { UNUSED; ILOG("SDL_GameControllerGetAxis"); return (uint64_t)(int64_t)plat_axis((int)rdx); }
SDLN(SDL_GameControllerRumble) { UNUSED; return (uint64_t)-1; }
SDLN(SDL_JoystickOpen) { UNUSED; ILOG("SDL_JoystickOpen"); if (!g_joystick) g_joystick = (uint32_t)(uintptr_t)calloc(1, 64); return g_joystick; }
SDLN(SDL_JoystickClose) { UNUSED; return 0; }
SDLN(SDL_JoystickInstanceID) { UNUSED; ILOG("SDL_JoystickInstanceID"); return 0; }
SDLN(SDL_JoystickName) { UNUSED; return (uint32_t)(uintptr_t)"PS Vita"; }
SDLN(SDL_JoystickNumButtons) { UNUSED; return 15; }
SDLN(SDL_JoystickNumHats) { UNUSED; return 0; }
SDLN(SDL_JoystickGetButton) {
    UNUSED; ILOG("SDL_JoystickGetButton");
    { static uint32_t vistos; int b = (int)rdx & 31; if (!(vistos & (1u << b))) { vistos |= 1u << b; esa_log("[mando] el juego consulta el boton de joystick %d\n", (int)rdx); } }
    return plat_button((int)rdx);
}
SDLN(SDL_JoystickGetAxis) { UNUSED; ILOG("SDL_JoystickGetAxis"); return (uint64_t)(int64_t)plat_axis((int)rdx); }
SDLN(SDL_JoystickGetHat) { UNUSED; ILOG("SDL_JoystickGetHat"); return 0; }
SDLN(SDL_JoystickRumble) { UNUSED; return (uint64_t)-1; }

/* ---- eventos: aviso de mando conectado al principio, botones y salida */
/* Controles: el juego (Chowdren) lee el mando de forma nativa con SDL_GameControllerGetButton y cambia solo a su
   modo mando (Cruz = saltar/aceptar, cruceta = mover). Si ademas llegan teclas, cambia a su modo teclado y deja de
   hacer caso al mando: por eso, por defecto, NO se emulan teclas (modo 2), visto en la Vita .67.
   Depuracion: ux0:data/esa/mando.txt con un numero (bits): 1 = sin eventos de mando, 2 = sin eventos de teclado,
   4 = SDL_GameControllerGetButton siempre 0. Ej.: 0 = mando + teclas emuladas. */
static int g_mando_modo = -1;
static int mando_modo(void) {
    if (g_mando_modo < 0) {
        g_mando_modo = 2; FILE *f = fopen(ESA_DATA "mando.txt", "r");
        if (f) { if (fscanf(f, "%d", &g_mando_modo) != 1) g_mando_modo = 0; fclose(f); esa_log("[mando] modo de depuracion %d\n", g_mando_modo); }
    }
    return g_mando_modo;
}
static int fill_event(uint32_t ev) {
    static int win_ev;
    if (g_window && win_ev < 3) {
        /* SDL manda al crear la ventana: SHOWN(1), EXPOSED(3), FOCUS_GAINED(12) */
        static const uint8_t evs[3] = { 1, 3, 12 };
        memset(PTR(ev), 0, 56); S32(ev, 0x200); S32(ev + 4, (uint32_t)(esa_ticks_us() / 1000)); S32(ev + 8, 1); S8(ev + 12, evs[win_ev++]);
        return 1;
    }
    if (!g_added_sent) {
        g_added_sent = 1; memset(PTR(ev), 0, 56);
        S32(ev, 0x653 /* SDL_CONTROLLERDEVICEADDED */); S32(ev + 4, (uint32_t)(esa_ticks_us() / 1000)); S32(ev + 8, 0);
        return 1;
    }
    /* cada cambio de boton: evento de mando y, si tiene tecla asociada, evento de teclado (el juego se maneja con teclado) */
    static int pend_key = -1, pend_down;
    /* teclas emuladas (solo depuracion, modo sin el bit 2): controles de teclado por defecto del juego */
    static const int sc[16] = { 27 /*A:X*/, 82 /*B:arriba*/, 6 /*X:C*/, 25 /*Y:V*/, 22 /*Back:S*/, -1, 40 /*Start:Enter*/, -1, -1,
                                41 /*LB:Esc*/, 29 /*RB:Z*/, 82, 81, 80, 79, -1 };
    static const int sym[16] = { 'x', 0x40000052, 'c', 'v', 's', -1, 13, -1, -1, 27, 'z', 0x40000052, 0x40000051, 0x40000050, 0x4000004f, -1 };
    if (pend_key >= 0 && (mando_modo() & 2)) pend_key = -1;
    if (pend_key >= 0) {
        { static int nl; if (nl++ < 40) esa_log("[mando] tecla %s scancode %d sym 0x%x\n", pend_down ? "abajo" : "arriba", sc[pend_key], sym[pend_key]); }
        memset(PTR(ev), 0, 56);
        S32(ev, pend_down ? 0x300 : 0x301); S32(ev + 4, (uint32_t)(esa_ticks_us() / 1000)); S32(ev + 8, 1);
        S8(ev + 12, (uint8_t)pend_down); S32(ev + 16, sc[pend_key]); S32(ev + 20, sym[pend_key]);
        pend_key = -1; return 1;
    }
    int btn, down;
    while (plat_next_button_event(&btn, &down)) {
        if (btn >= 0 && btn < 16 && sc[btn] >= 0) { pend_key = btn; pend_down = down; }
        if (mando_modo() & 1) { if (pend_key >= 0) return fill_event(ev); continue; }
        { static int nl; if (nl++ < 40) esa_log("[mando] evento de mando boton %d %s\n", btn, down ? "abajo" : "arriba"); }
        memset(PTR(ev), 0, 56);
        S32(ev, down ? 0x651 : 0x652); S32(ev + 4, (uint32_t)(esa_ticks_us() / 1000)); S32(ev + 8, 0);
        S8(ev + 12, (uint8_t)btn); S8(ev + 13, (uint8_t)down);
        if (btn >= 0 && btn < 16 && sc[btn] >= 0) { pend_key = btn; pend_down = down; }
        return 1;
    }
    if (plat_quit_requested()) { memset(PTR(ev), 0, 56); S32(ev, 0x100); return 1; }
    return 0;
}
SDLN(SDL_PollEvent) {
    UNUSED; plat_poll();
    if (!rcx) return g_added_sent == 0;
    return fill_event((uint32_t)rcx);
}
SDLN(SDL_WaitEvent) { UNUSED; for (;;) { plat_poll(); if (fill_event((uint32_t)rcx)) return 1; plat_sleep_ms(5); } }
