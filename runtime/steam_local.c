/* Steam falso con logros LOCALES. El juego (Chowdren) carga steam_api64.dll con SDL_LoadObject/SDL_LoadFunction y habla con
 * ISteamUserStats012 / ISteamApps008 por vtable. Aqui no hay Steam: SDL_LoadObject("steam_api64.dll") devuelve un
 * identificador falso y SDL_LoadFunction devuelve estas funciones. Los logros se guardan en
 * ux0:data/esa/save/logros.txt (una linea por logro: "ach_xxx <hora unix>").
 *   ISteamUserStats012: 0 RequestCurrentStats, 6 GetAchievement, 7 SetAchievement, 8 ClearAchievement,
 *   9 GetAchievementAndUnlockTime, 10 StoreStats, 21 ResetAllStats.  ISteamApps008: 4 GetCurrentGameLanguage, 6 BIsSubscribedApp. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/stat.h>
#include "esa.h"

void overlay_toast(const char *id);
#define STEAM_HANDLE 0x53544d01u
#define MAXL 128
static struct { char n[48]; long t; } L[MAXL];
static int nl, cargado;
static const char *RUTA = ESA_DATA "save/logros.txt";
#include <dirent.h>
/* logrotest.txt o logrotest_<sufijo>.txt (el agente no reescribe una ruta ya usada: VitaComun 06) */
static int hay_logrotest(void) {
    DIR *d = opendir(ESA_DATA); if (!d) return 0; struct dirent *e; int r = 0;
    while ((e = readdir(d))) if (!strncmp(e->d_name, "logrotest", 9)) r = 1;
    closedir(d); return r;
}

static void guarda(void) {
    mkdir(ESA_DATA "save", 0777);
    FILE *f = fopen(RUTA, "w"); if (!f) { esa_log("[logros] no se pudo escribir %s\n", RUTA); return; }
    for (int i = 0; i < nl; i++) fprintf(f, "%s %ld\n", L[i].n, L[i].t);
    fclose(f);
}
static void carga(void) {
    if (cargado) return; cargado = 1;
    FILE *f = fopen(RUTA, "r"); if (!f) return;
    char n[48]; long t;
    while (nl < MAXL && fscanf(f, "%47s %ld", n, &t) == 2) { strcpy(L[nl].n, n); L[nl].t = t; nl++; }
    fclose(f); esa_log("[logros] %d logros cargados de %s\n", nl, RUTA);
}
static int busca(const char *n) { for (int i = 0; i < nl; i++) if (!strcmp(L[i].n, n)) return i; return -1; }

#define M(name) static uint64_t name(uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, uint32_t sp)
static int ntr; static void tr(const char *w, uint64_t a, uint64_t b) { if (ntr++ < 12) esa_log("[logros] llamada %s (0x%llx, 0x%llx)\n", w, (unsigned long long)a, (unsigned long long)b); }
M(s_ret0) { UNUSED; tr("ret0", rcx, rdx); return 0; }
M(s_ret1) { UNUSED; tr("ret1", rcx, rdx); return 1; }
M(s_init) { UNUSED; carga();
    { if (hay_logrotest()) { overlay_toast("ach_key"); overlay_toast("ach_spider"); esa_log("[logros] prueba de avisos (logrotest.txt): dos avisos, sin desbloquear nada\n"); } } esa_log("[logros] Steam local listo (sin Steam; logros en %s)\n", RUTA); return 0; }  /* k_ESteamAPIInitResult_OK */
M(s_user) { UNUSED; return 1; }

/* ---- objetos: [0] = vtable */
static uint32_t nuevo_obj(uint64_t vt) { uint32_t g = (uint32_t)(uintptr_t)calloc(1, 16); S64(g, vt); return g; }
static uint32_t o_stats, o_apps, o_gen, o_friends;
static uint64_t vt_gen(void) { static uint64_t v; if (!v) { fn_t f[256]; for (int i = 0; i < 256; i++) f[i] = s_ret0; v = esa_make_vtbl(f, 256); } return v; }

M(u_get) {   /* GetAchievement(nombre, bool *logrado) */
    static int ng; if (ng++ < 5) esa_log("[logros] el juego pregunta por %s\n", GSTR(rdx));
    UNUSED; carga(); int i = busca(GSTR(rdx)); if (r8) *(uint8_t *)PTR(r8) = i >= 0; return 1;
}
M(u_set) {   /* SetAchievement(nombre) */
    UNUSED; carga(); const char *n = GSTR(rdx);
    if (busca(n) < 0 && nl < MAXL) {
        strncpy(L[nl].n, n, 47); L[nl].t = (long)time(NULL); nl++; guarda();
        esa_log("[logros] DESBLOQUEADO %s (%d en total)\n", n, nl); overlay_toast(n);
    }
    return 1;
}
M(u_clear) { UNUSED; carga(); int i = busca(GSTR(rdx)); if (i >= 0) { L[i] = L[--nl]; guarda(); esa_log("[logros] borrado %s\n", GSTR(rdx)); } return 1; }
M(u_gettime) { UNUSED; carga(); int i = busca(GSTR(rdx)); if (r8) *(uint8_t *)PTR(r8) = i >= 0; if (r9 && i >= 0) S32((uint32_t)r9, (uint32_t)L[i].t); return 1; }
M(u_reset) { UNUSED; carga(); if (rdx) { nl = 0; guarda(); esa_log("[logros] todos los logros borrados\n"); } return 1; }
M(a_lang) { UNUSED; static uint32_t s; if (!s) { s = (uint32_t)(uintptr_t)strdup("english"); } return s; }

M(f_name) { UNUSED; static uint32_t s; if (!s) s = (uint32_t)(uintptr_t)strdup("Jugador"); return s; }   /* ISteamFriends017::GetPersonaName */
static void crea_objetos(void) {
    if (o_stats) return;
    fn_t u[32]; for (int i = 0; i < 32; i++) u[i] = s_ret0;
    u[0] = s_ret1; u[3] = s_ret1; u[4] = s_ret1; u[5] = s_ret1; u[6] = u_get; u[7] = u_set; u[8] = u_clear; u[9] = u_gettime; u[10] = s_ret1; u[21] = u_reset;
    o_stats = nuevo_obj(esa_make_vtbl(u, 32));
    fn_t a[32]; for (int i = 0; i < 32; i++) a[i] = s_ret0;
    a[4] = a_lang; a[6] = s_ret1; a[0] = s_ret1;
    o_apps = nuevo_obj(esa_make_vtbl(a, 32));
    fn_t fr[64]; for (int i = 0; i < 64; i++) fr[i] = s_ret0; fr[0] = f_name;
    o_friends = nuevo_obj(esa_make_vtbl(fr, 64));
    o_gen = nuevo_obj(vt_gen());
}
static uint32_t interfaz(const char *v) {
    crea_objetos();
    if (!strncmp(v, "STEAMUSERSTATS_INTERFACE_VERSION", 32)) return o_stats;
    if (!strncmp(v, "STEAMAPPS_INTERFACE_VERSION", 27)) return o_apps;
    if (!strncmp(v, "SteamFriends", 12)) return o_friends;
    static int nlog; if (nlog++ < 12) esa_log("[logros] interfaz %s: objeto generico (todo devuelve 0)\n", v);
    return o_gen;
}
M(s_find) { UNUSED; return interfaz(GSTR(rdx)); }       /* SteamInternal_FindOrCreateUserInterface(usuario, version) */
M(s_create) { UNUSED; return interfaz(GSTR(rcx)); }     /* SteamInternal_CreateInterface(version) */
extern fn_t x64_dispatch(uint64_t);
M(s_ctxinit) {   /* SteamInternal_ContextInit(datos): { void (*pFn)(void *ctx); uintptr counter; ctx... } -> &ctx */
    UNUSED; uint32_t d = (uint32_t)rcx; tr("ContextInit", d, L64(d));
    if (L64(d + 8) == 0) {
        uint32_t pfn = (uint32_t)L64(d); S64(d + 8, 1);
        uint32_t st = ((sp - 0x400) & ~15u) - 8;
        if (pfn) x64_dispatch(pfn)(d + 16, 0, 0, 0, st);
    }
    return d + 16;
}

uint64_t steam_local_func(const char *n) {
    fn_t f = 0;
    if (!strcmp(n, "SteamInternal_SteamAPI_Init")) f = s_init;
    else if (!strcmp(n, "SteamAPI_RestartAppIfNecessary")) f = s_ret0;
    else if (!strcmp(n, "SteamAPI_RegisterCallback") || !strcmp(n, "SteamAPI_UnregisterCallback") || !strcmp(n, "SteamAPI_RunCallbacks")) f = s_ret0;
    else if (!strcmp(n, "SteamAPI_GetHSteamUser") || !strcmp(n, "SteamAPI_GetHSteamPipe")) f = s_user;
    else if (!strcmp(n, "SteamInternal_ContextInit")) f = s_ctxinit;
    else if (!strcmp(n, "SteamInternal_CreateInterface")) f = s_create;
    else if (!strcmp(n, "SteamInternal_FindOrCreateUserInterface")) f = s_find;
    if (!f) { esa_log("[logros] funcion de Steam sin implementar: %s\n", n); return 0; }
    uint64_t vt = esa_make_vtbl(&f, 1); return L64((uint32_t)vt);
}
int steam_local_es(const char *lib) { return strstr(lib, "steam_api") != NULL; }
uint32_t steam_local_handle(void) { return STEAM_HANDLE; }

/* ---- lista para la capa de pantalla: ids que trae el juego (strings del .exe) y nombre visible.
 * Los nombres son provisionales (el juego solo trae los ids; los nombres reales estan en Steam). */
static const struct { const char *id, *nombre; } LISTA[] = {
    {"ach_ai", "IA"}, {"ach_alien", "Alienígena"}, {"ach_beetle", "Escarabajo"}, {"ach_bikeH", "Moto H"}, {"ach_crown", "Corona"},
    {"ach_end", "Final"}, {"ach_eye", "Ojo"}, {"ach_final", "Final definitivo"}, {"ach_guarda", "Guardián A"}, {"ach_guardb", "Guardián B"},
    {"ach_guardc", "Guardián C"}, {"ach_jelly", "Medusa"}, {"ach_key", "Llave"}, {"ach_mending", "Reparación"}, {"ach_multicore", "Multinúcleo"},
    {"ach_overgrowth", "Maleza"}, {"ach_plague", "Plaga"}, {"ach_scrapping", "Chatarra"}, {"ach_secret", "Secreto"}, {"ach_secretb", "Secreto B"},
    {"ach_security", "Seguridad"}, {"ach_serpent", "Serpiente"}, {"ach_spider", "Araña"}, {"ach_spirit", "Espíritu"}, {"ach_statue", "Estatua"},
    {"ach_surface", "Superficie"},
};
#define NLISTA ((int)(sizeof LISTA / sizeof *LISTA))
int steam_local_total(void) { return NLISTA; }
int steam_local_cuenta(void) { carga(); int c = 0; for (int i = 0; i < NLISTA; i++) c += busca(LISTA[i].id) >= 0; return c; }
int steam_local_logrado_i(int i) { carga(); return i >= 0 && i < NLISTA && busca(LISTA[i].id) >= 0; }
const char *steam_local_nombre_i(int i) { return i >= 0 && i < NLISTA ? LISTA[i].nombre : ""; }
const char *steam_local_nombre_id(const char *id) { for (int i = 0; i < NLISTA; i++) if (!strcmp(LISTA[i].id, id)) return LISTA[i].nombre; return id; }
