/* Herramientas de prueba por archivos (el futuro menú de trucos), como en Valdis/Momodora/Vagante (VitaComun 06).
 *
 * Cómo cambia de sala ESA (Clickteam Fusion + Chowdren, todo el mapa es un solo frame):
 *  - valores globales del frame: doubles en [frame+0x102d8]; global[0] = X de la sala, global[1] = Y.
 *  - el grupo de eventos "cargar sala" es el byte [frame+0x105be]: al activarlo, el cargador (rva 0x137310) arma
 *    "./Data\" + X + "-" + Y + ".arr", lee la sala y vuelve a poner el byte a 0 (rva 0x14c1e8).
 *  - el propio juego teletransporta así (rva 0x2b3680: global[0]=18, global[1]=9 y activa el grupo).
 * Este archivo engancha ese evento (se llama en cada frame de juego con rcx = frame) y hace lo mismo.
 *
 * Archivos en ux0:data/esa/ (se leen una vez, al primer frame de juego):
 *  warp.txt   "X Y"          salta a la sala X-Y tras 120 frames de juego.
 *  tour.txt   recorrido:     líneas "FRAMES n" (frames medidos por sala, 240 por defecto), "DESDE i" (empezar en la
 *                            sala i del listado, para seguir tras un cierre), "todas" (todas las Data/N-M.arr) o "X Y".
 *  dios.txt   (vacío)        modo dios: la vida (Contador [frame+0x3ab0]) no baja. Con tour está siempre activo (con warp, no).
 *  vida.txt   (vacío) o "PON k v [frame]": registra cambios de enteros en alterables de 32 objetos y globales; PON
 *                            escribe el alterable k del jugador ([frame+0x2508]) en ese frame.
 *  Cada sala escribe "[recorrido] i/n sala X-Y: carga ms, fps, media ms, peor ms, frames perdidos (>25 ms)" en el registro.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include "esa.h"
#include "protos.h"

#define MAXS 400
static int sx[MAXS], sy[MAXS], ns, cur, frames_sala = 240, desde, leido, activo, es_tour, sindios;
static int estado, cuenta, n_meas, over;
static uint64_t t_prev, t_warp, sum_us, peor_us, carga_us;
enum { E_ESPERA, E_SALTA, E_CARGA, E_MIDE, E_FIN };

static double L64d(uint32_t a) { double v; memcpy(&v, PTR(a), 8); return v; }
static int cmp_sala(const void *a, const void *b) { const int *x = a, *y = b; return x[0] != y[0] ? x[0] - y[0] : x[1] - y[1]; }
static void todas(void) {
    DIR *d = opendir(ESA_DATA "Data"); if (!d) { esa_log("[recorrido] no se pudo abrir Data/\n"); return; }
    static int tmp[MAXS][2]; int n = 0; struct dirent *e;
    while ((e = readdir(d)) && n < MAXS) {
        int x, y; char c;
        if (sscanf(e->d_name, "%d-%d.ar%c", &x, &y, &c) == 3 && c == 'r') { tmp[n][0] = x; tmp[n][1] = y; n++; }
    }
    closedir(d);
    qsort(tmp, n, sizeof tmp[0], cmp_sala);
    for (int i = 0; i < n && ns < MAXS; i++) { sx[ns] = tmp[i][0]; sy[ns] = tmp[i][1]; ns++; }
}
/* archivo de control "<base>.txt" o "<base>_<sufijo>.txt": el de nombre mayor (sufijo con la hora). El agente no deja
   volver a escribir una ruta ya usada (VitaComun 06), por eso cada subida lleva sufijo nuevo. */
static FILE *abrir_ctl(const char *base) {
    DIR *d = opendir(ESA_DATA); if (!d) return NULL;
    char mejor[256] = ""; struct dirent *e; size_t n = strlen(base);
    while ((e = readdir(d))) {
        size_t l = strlen(e->d_name);
        if (!strncmp(e->d_name, base, n) && l >= n + 4 && !strcmp(e->d_name + l - 4, ".txt") &&
            (e->d_name[n] == '.' || e->d_name[n] == '_') && strcmp(e->d_name, mejor) > 0)
            snprintf(mejor, sizeof mejor, "%s", e->d_name);
    }
    closedir(d);
    if (!mejor[0]) return NULL;
    char p[300]; snprintf(p, sizeof p, ESA_DATA "%s", mejor);
    esa_log("[trucos] archivo de control: %s\n", mejor);
    return fopen(p, "r");
}
static void leer(void) {
    leido = 1; char l[128]; FILE *f;
    if ((f = abrir_ctl("warp"))) {
        if (fgets(l, sizeof l, f) && sscanf(l, "%d %d", &sx[0], &sy[0]) == 2) { ns = 1; frames_sala = 1 << 30; activo = 1; }
        fclose(f); esa_log("[warp] salto a la sala %d-%d\n", sx[0], sy[0]);
    }
    if (!activo && (f = abrir_ctl("tour"))) {         /* con warp activo se ignora el tour (uno vacío lo anulaba) */
        ns = 0;
        while (fgets(l, sizeof l, f)) {
            int a, b;
            if (sscanf(l, "FRAMES %d", &a) == 1) frames_sala = a;
            else if (sscanf(l, "DESDE %d", &a) == 1) desde = a;
            else if (!strncmp(l, "todas", 5)) todas();
            else if (!strncmp(l, "SINDIOS", 7)) sindios = 1;   /* recorrido sin modo dios (para provocar muertes) */
            else if (sscanf(l, "%d %d", &a, &b) == 2 && ns < MAXS) { sx[ns] = a; sy[ns] = b; ns++; }
        }
        fclose(f); activo = ns > 0; es_tour = activo && !sindios; cur = desde < ns ? desde : ns;
        esa_log("[recorrido] %d salas, %d frames por sala, desde la %d\n", ns, frames_sala, cur);
    }
}

volatile unsigned g_frames_juego;   /* frames con el frame de partida activo (d3d9.c lo usa para trazar el GAME OVER) */
uint64_t HOOK_trucos_frame(uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, uint32_t sp) {
    g_frames_juego++;
    uint64_t r = F_2b3680_orig(rcx, rdx, r8, r9, sp);
    if (!leido) leer();
#ifdef X64_PROF
    { extern void rapido_frame(void); rapido_frame(); }
#endif
    uint32_t fr = (uint32_t)rcx, gv = (uint32_t)L64(fr + 0x102d8);
    { /* depuracion: con ux0:data/esa/globales.txt, cada 60 frames escribe los valores globales que cambiaron */
        static int g_on = -1, gc; static double prev[128];
        if (g_on < 0) { FILE *f = abrir_ctl("globales"); g_on = f != NULL; if (f) fclose(f); }
        if (g_on && ++gc % 60 == 0) {
            int nl = 0;
            for (int i = 0; i < 128 && nl < 24; i++) {
                double v; memcpy(&v, PTR(gv + 8 * i), 8);
                if (v != prev[i]) { esa_log("[globales] frame %d: global[%d] %g -> %g\n", gc, i, prev[i], v); prev[i] = v; nl++; }
            }
        }
    }
    { /* depuracion: con ux0:data/esa/vida.txt registra los cambios de valores enteros pequeños (0..1000) en los
         alterables (doubles desde inst+0x2e8) de los 32 objetos que el código usa con alterables y en los globales.
         Los que cambian sin parar (posiciones, temporizadores) se callan tras 12 cambios. Sirve para encontrar la vida
         del jugador: saltar a una sala que mata (0-3) y mirar qué valor baja a 0 antes del game over. */
        static const uint16_t OB[] = { 0x810,0x858,0x10c8,0x1620,0x1668,0x16b0,0x19c8,0x1a10,0x1ae8,0x1b30,0x1b78,
            0x1bc0,0x1c08,0x2160,0x21a8,0x21f0,0x22c8,0x2508,0x48c0,0x6ba0,0x84f0,0x8fe8,0x9420,0x9fa8,0xaa10,0xb310,
            0xb6b8,0xb9d0,0xdb90,0xdf38,0xf0f0,0xf7f8 };
        enum { NO = sizeof OB / sizeof OB[0], NA = 26, NG = 128 };
        static int v_on = -1, vf, nlog; static double pv[NO + 1][NG]; static uint8_t nc[NO + 1][NG], ini[NO + 1];
        static int pon_k = -1, pon_f; static double pon_v;   /* "PON k v [frame]": escribe alt[k] del jugador (0x2508) una vez */
        if (v_on < 0) {
            FILE *f = abrir_ctl("vida"); v_on = f != NULL;
            if (f) { char l[64]; if (fgets(l, sizeof l, f) && sscanf(l, "PON %d %lf %d", &pon_k, &pon_v, &pon_f) >= 2 && pon_f <= 0) pon_f = 300; fclose(f); }
        }
        static double cont_v = -1; static int cont_f;          /* "CONT v frame": pone la vida (Contador 0x3ab0) a v */
        if (v_on == 1 && cont_v < 0) {
            FILE *f = abrir_ctl("vida"); char l[64];
            if (f) { if (fgets(l, sizeof l, f)) sscanf(l, "CONT %lf %d", &cont_v, &cont_f); fclose(f); }
            if (cont_v < 0) cont_v = -2;
        }
        if (v_on && cont_v >= 0 && vf == cont_f) {
            uint32_t cv = (uint32_t)L64(fr + 0x3ab0);
            if (cv) { memcpy(PTR(cv + 0xc0), &cont_v, 8); esa_log("[vida] f%d escrita vida (Contador 0x3ab0) = %g\n", vf, cont_v); }
        }
        if (v_on && pon_k >= 0 && vf == pon_f) {
            uint32_t lst = (uint32_t)L64(fr + 0x2508), in = lst ? (uint32_t)L64(lst + 0x20) : 0;
            if (in) { memcpy(PTR(in + 0x2e8 + 8 * pon_k), &pon_v, 8); esa_log("[vida] f%d escrito jugador alt[%d] = %g\n", vf, pon_k, pon_v); }
        }
        if (v_on && nlog < 3000) {
            vf++;
            for (int o = 0; o <= NO; o++) {
                uint32_t base; int n;
                if (o == NO) { base = gv; n = NG; }
                else {
                    uint32_t lst = (uint32_t)L64(fr + OB[o]); if (!lst) { ini[o] = 0; continue; }
                    uint32_t in = (uint32_t)L64(lst + 0x20); if (!in) { ini[o] = 0; continue; }
                    base = in + 0x2e8; n = NA;
                }
                for (int i = 0; i < n; i++) {
                    double v; memcpy(&v, PTR(base + 8 * i), 8);
                    if (ini[o] && v != pv[o][i] && nc[o][i] < 12) {
                        double a = pv[o][i];
                        if (a == (int)a && v == (int)v && a >= 0 && a <= 1000 && v >= -1 && v <= 1000) {
                            nc[o][i]++; nlog++;
                            if (o == NO) esa_log("[vida] f%d sala %g-%g global[%d] %g -> %g\n", vf, L64d(gv), L64d(gv + 8), i, a, v);
                            else esa_log("[vida] f%d sala %g-%g obj 0x%x alt[%d] %g -> %g\n", vf, L64d(gv), L64d(gv + 8), OB[o], i, a, v);
                        }
                    }
                    pv[o][i] = v;
                }
                ini[o] = 1;
            }
        }
    }
    { /* modo dios (con el recorrido o con ux0:data/esa/dios.txt): la vida es el objeto Contador [frame+0x3ab0],
         valor double en +0xc0 y maximo int en +0xcc (10 al empezar). El daño llama a Counter::sub (rva 0x41d890)
         con max(1, daño del enemigo - defensa); el HUD copia el valor en el alterable 4 del jugador (rva 0x378de0). */
        static int d_on = -1, nl;
        if (d_on < 0) { FILE *f = abrir_ctl("dios"); d_on = f != NULL; if (f) fclose(f); if (d_on) esa_log("[dios] activo\n"); }
        uint32_t cv = (uint32_t)L64(fr + 0x3ab0);
        if ((d_on || es_tour) && cv) {
            double v = L64d(cv + 0xc0); int32_t mx; memcpy(&mx, PTR(cv + 0xcc), 4);
            if (mx > 0 && v < mx) {
                if (nl++ < 40) esa_log("[dios] vida %g/%d -> %d (sala %g-%g)\n", v, mx, mx, L64d(gv), L64d(gv + 8));
                double m = mx; memcpy(PTR(cv + 0xc0), &m, 8);
            }
        }
    }
    if (!activo) return r;
    uint64_t t = esa_ticks_us(), dt = t_prev ? t - t_prev : 0; t_prev = t;
    if (dt > 2000000 && estado != E_ESPERA)
        esa_log("[recorrido] aviso: %.1f s fuera del frame de juego (game over o menu) durante la sala %d-%d\n",
                dt / 1e6, sx[cur < ns ? cur : ns - 1], sy[cur < ns ? cur : ns - 1]);
    switch (estado) {
    case E_ESPERA:
        if (++cuenta >= 120) estado = E_SALTA;
        break;
    case E_SALTA: {
        if (cur >= ns) { estado = E_FIN; esa_log("[recorrido] fin: %d salas\n", ns); break; }
        double x = sx[cur], y = sy[cur];
        memcpy(PTR(gv), &x, 8); memcpy(PTR(gv + 8), &y, 8);
        S8(fr + 0x105be, 1);
        esa_log("[recorrido] entra %d/%d sala %d-%d\n", cur + 1, ns, sx[cur], sy[cur]);
        estado = E_CARGA; t_warp = t; cuenta = 0; carga_us = 0;
        break; }
    case E_CARGA:
        if (dt > carga_us) carga_us = dt;
        if (L8(fr + 0x105be) == 0 || ++cuenta > 600) {
            if (cuenta > 600) esa_log("[recorrido] aviso: la sala %d-%d no termino de cargar en 600 frames\n", sx[cur], sy[cur]);
            estado = E_MIDE; n_meas = 0; sum_us = peor_us = 0; over = 0; cuenta = 0;
        }
        break;
    case E_MIDE:
        if (cuenta++ < 10) break;                     /* deja pasar los primeros frames tras la carga */
        sum_us += dt; if (dt > peor_us) peor_us = dt; if (dt > 25000) over++;   /* vsync perdido: un frame de 33 ms */
        if (++n_meas >= frames_sala) {
            double med = sum_us / (double)n_meas / 1000.0;
            double gx, gy; memcpy(&gx, PTR(gv), 8); memcpy(&gy, PTR(gv + 8), 8);
            esa_log("[recorrido] %d/%d sala %d-%d: carga %.0f ms, %.1f fps, media %.2f ms, peor %.2f ms, %d frames perdidos (>25 ms)%s (globales ahora %g-%g)\n",
                    cur + 1, ns, sx[cur], sy[cur], carga_us / 1000.0, 1000.0 / med, med, peor_us / 1000.0, over,
                    (1000.0 / med < 58 || over > n_meas / 50) ? " [CPU-bound] sala lenta: logica traducida en el hilo principal" : " [ok]", gx, gy);
            cur++; estado = E_SALTA;
        }
        break;
    }
    return r;
}
