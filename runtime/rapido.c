/* Caminos rápidos nativos para funciones calientes del juego traducido (medidas con PROF=1 en la Vita).
 *
 * rva 0x6c690: prueba de colisión de Chowdren entre dos objetos (rcx = a, rdx = b, r8 = caja de b).
 *   Caja = 4 int32 (x1, y1, x2, y2); a+0x10 bit 0 = "colisión por caja", a+0x11 = tipo de forma.
 *   Casi todas las llamadas acaban en el rechazo por cajas (no se tocan): eso se hace aquí en C nativo y solo se
 *   llama a la traducción cuando las cajas se solapan. En la sala 22-8 esta función y sus bucles eran el 58 % del
 *   tiempo (24 fps, 39,8 ms de lógica por frame a 333 MHz).
 *   El original, al rechazar, devuelve al = 0 con el resto de rax = r8 (mov rax,r8 / xor al,al): se imita igual.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "esa.h"
#include "protos.h"

#ifdef X64_PROF
/* con PROF=1: llamadas por frame y quién llama (dirección de retorno en la pila del juego) */
static uint32_t c_rva[64], c_n[64], c_tot, c_rech;
void rapido_frame(void) {
    static int fr;
    if (++fr % 300) return;
    char b[700]; int o = 0;
    for (int i = 0; i < 64 && c_rva[i]; i++) if (c_n[i] > c_tot / 100) o += snprintf(b + o, sizeof b - o, " %x:%u", c_rva[i], c_n[i] / 300);
    esa_log("[colision] %u llamadas por frame (%u%% rechazadas por caja); por llamador:%s\n", c_tot / 300, c_tot ? c_rech * 100 / c_tot : 0, b);
    memset(c_rva, 0, sizeof c_rva); memset(c_n, 0, sizeof c_n); c_tot = c_rech = 0;
}
#endif

uint64_t HOOK_colision(uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, uint32_t sp) {
    const int32_t *a = PTR(rcx), *b = PTR(r8);
#ifdef X64_PROF
    {
        uint32_t ret = (uint32_t)L64(sp) - IMG; c_tot++;
        for (int i = 0; i < 64; i++) if (!c_rva[i] || c_rva[i] == ret) { c_rva[i] = ret; c_n[i]++; break; }
        if (a[2] <= b[0] || a[3] <= b[1] || a[0] >= b[2] || a[1] >= b[3]) c_rech++;
    }
#endif
    if (a[2] <= b[0] || a[3] <= b[1] || a[0] >= b[2] || a[1] >= b[3])
        return r8 & ~(uint64_t)0xff;
    return F_6c690_orig(rcx, rdx, r8, r9, sp);
}

/* rva 0x6d1d0: "A choca con B" de Chowdren (condición de colisión entre dos grupos de objetos seleccionados).
 *   rcx = B: int n + [+8] arreglo de n ObjectList*;  rdx = A: [+8] arreglo de ObjectList* terminado en 0.
 *   ObjectList: [+8] elementos de 16 bytes {FrameObject *obj; int32 siguiente} (el 0 es la cabeza de la selección),
 *   [+0x10] tamaño. FrameObject: [+0x10] capa, [+0x18] banderas, [+0x28] forma de colisión (caja en forma+8).
 *   Quita de la selección de A los que no chocan con nada, deja en B solo los que chocan y devuelve si hubo alguno.
 *   Reescrita en C con el mismo orden de lecturas y escrituras que el original (A y B pueden ser la misma lista).
 *   En la sala 22-8 era el 54 % del tiempo (unas 7300 pruebas de colisión por frame). */
#define Q(a) ((uint32_t)L64(a))
#define I(a) ((int32_t)L32(a))
static uint32_t *g_bits; static int g_nbits;
static uint64_t solapa_nativo(uint64_t rcx, uint64_t rdx, uint32_t sp);
/* verificación (ux0:data/esa/verifica.txt): cada llamada se hace con el original y con la nativa sobre la misma
   selección y se comparan el resultado y todos los enlaces "siguiente" de A y B. */
#define VMAX 64
#include <dirent.h>
static int hay_ctl(const char *base) {   /* ux0:data/esa/<base>.txt o <base>_<sufijo>.txt (el agente no reescribe rutas usadas) */
    DIR *d = opendir(ESA_DATA); if (!d) return 0;
    struct dirent *e; size_t n = strlen(base); int r = 0;
    while ((e = readdir(d))) if (!strncmp(e->d_name, base, n) && (e->d_name[n] == '.' || e->d_name[n] == '_')) r = 1;
    closedir(d); return r;
}
static int v_on = -1; static unsigned v_n, v_mal;
static int listas(uint32_t A, uint32_t B, uint32_t *ls) {
    int n = 0;
    for (int k = 0; k < I(B) && n < VMAX; k++) ls[n++] = Q(Q(B + 8) + 8 * k);
    for (int k = 0; n < VMAX; k++) { uint32_t L = Q(Q(A + 8) + 8 * k); if (!L) break; ls[n++] = L; }
    return n;
}
static void guarda(uint32_t *ls, int n, int32_t **dst) {
    for (int i = 0; i < n; i++) {
        int sz = I(ls[i] + 0x10); uint32_t it = Q(ls[i] + 8);
        dst[i] = realloc(dst[i], (sz > 0 ? sz : 1) * 4);
        for (int j = 0; j < sz; j++) dst[i][j] = I(it + 16 * j + 8);
    }
}
static void pone(uint32_t *ls, int n, int32_t **src) {
    for (int i = 0; i < n; i++) { int sz = I(ls[i] + 0x10); uint32_t it = Q(ls[i] + 8); for (int j = 0; j < sz; j++) S32(it + 16 * j + 8, src[i][j]); }
}
uint64_t HOOK_solapa(uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, uint32_t sp) {
    if (v_on < 0) { v_on = hay_ctl("verifica"); if (v_on) esa_log("[verifica] solapa: original contra nativa en cada llamada\n"); }
    if (!v_on) return solapa_nativo(rcx, rdx, sp);
    static int32_t *antes[VMAX], *orig[VMAX], *nat[VMAX]; uint32_t ls[VMAX];
    int n = listas((uint32_t)rdx, (uint32_t)rcx, ls);
    guarda(ls, n, antes);
    uint64_t ro = F_6d1d0_orig(rcx, rdx, r8, r9, sp) & 0xff;
    guarda(ls, n, orig); pone(ls, n, antes);
    uint64_t rn = solapa_nativo(rcx, rdx, sp) & 0xff;
    guarda(ls, n, nat);
    int mal = ro != rn;
    for (int i = 0; i < n && !mal; i++) { int sz = I(ls[i] + 0x10); for (int j = 0; j < sz; j++) if (orig[i][j] != nat[i][j]) { mal = 1; break; } }
    v_n++;
    if (mal) { pone(ls, n, orig); if (v_mal++ < 20) esa_log("[verifica] solapa DISTINTA en la llamada %u: original %d, nativa %d\n", v_n, (int)ro, (int)rn); }
    if (v_n % 10000 == 0) esa_log("[verifica] solapa: %u llamadas comparadas, %u distintas\n", v_n, v_mal);
    return ro;
}
/* B en un arreglo compacto (una lectura dispersa por objeto y llamada, no por par): caja de la forma, objeto, banderas,
   capa y número de bit. Los elementos de B sin forma se quitan de la selección al llegar al primer objeto de A con
   forma, con las mismas escrituras que hace el original en esa primera pasada. */
typedef struct { int32_t x1, y1, x2, y2; uint64_t objq, capa; uint32_t col, flags, bit, pad; } rb_t;
static rb_t *g_rb; static int g_nrb;
static int fase1_rapida(uint32_t al, int nb, uint32_t bl, uint32_t sp2) {
    int n = 0, quitados = 0, alguno = 0;
    for (int li = 0;; li++) {
        uint32_t L = Q(al + 8 * li); if (!L) break;
        uint32_t it = Q(L + 8);
        int prev = 0, idx = I(it + 8);
        while (idx) {
            uint64_t objq = L64(it + 16 * idx); uint32_t obj = (uint32_t)objq; int next = I(it + 16 * idx + 8);
            if (!L64(obj + 0x28)) { S32(it + 16 * prev + 8, next); idx = next; continue; }
            if (!quitados) {                         /* primera pasada por B: quitar los sin forma y copiar el resto */
                quitados = 1; int off = 0;
                for (int k = 0; k < nb; k++) {
                    uint32_t BL = Q(bl + 8 * k), bit = Q(BL + 8);
                    int bprev = 0, bi = I(bit + 8);
                    while (bi) {
                        uint64_t boq = L64(bit + 16 * bi); uint32_t bo = (uint32_t)boq; int bn = I(bit + 16 * bi + 8);
                        uint32_t bcol = Q(bo + 0x28);
                        if (!L64(bo + 0x28)) { S32(bit + 16 * bprev + 8, bn); bi = bn; continue; }
                        if (n >= g_nrb) { g_nrb = g_nrb ? g_nrb * 2 : 256; g_rb = realloc(g_rb, g_nrb * sizeof(rb_t)); }
                        rb_t *r = &g_rb[n++]; const int32_t *bx = PTR(bcol + 8);
                        r->x1 = bx[0]; r->y1 = bx[1]; r->x2 = bx[2]; r->y2 = bx[3];
                        r->objq = boq; r->capa = L64(bo + 0x10); r->col = bcol; r->flags = L32(bo + 0x18);
                        r->bit = (uint32_t)(off + bi - 1);
                        bprev = bi; bi = bn;
                    }
                    off += I(BL + 0x10) - 1;
                }
            }
            int hay = 0;
            uint32_t acol = Q(obj + 0x28), pa = acol ? acol + 8 : 0;
            if (!(L32(obj + 0x18) & 0x4082)) {
                const int32_t *ab = PTR(pa); int32_t ax1 = ab[0], ay1 = ab[1], ax2 = ab[2], ay2 = ab[3];
                uint64_t capa = L64(obj + 0x10);
                for (int j = 0; j < n; j++) {
                    const rb_t *r = &g_rb[j];
                    if (r->x2 <= ax1 || r->y2 <= ay1 || r->x1 >= ax2 || r->y1 >= ay2) continue;   /* rechazo por caja */
                    if (r->objq == objq || (r->flags & 0x4080) || r->capa != capa) continue;
                    if (F_6c690_orig(r->col + 8, pa, pa, 0, sp2) & 0xff) {
                        alguno = hay = 1; g_bits[r->bit >> 5] |= 1u << (r->bit & 31);
                    }
                }
            }
            if (!hay) S32(it + 16 * prev + 8, next); else prev = idx;
            idx = next;
        }
    }
    return alguno;
}
static uint64_t solapa_nativo(uint64_t rcx, uint64_t rdx, uint32_t sp) {
    uint32_t B = (uint32_t)rcx, A = (uint32_t)rdx;
    int nb = I(B); uint32_t bl = Q(B + 8);
    if (nb <= 0) return 0;
    int total = 0;
    for (int k = 0; k < nb; k++) total += I(Q(bl + 8 * k) + 0x10) - 1;
    if (total <= 0) return 0;
    int nw = (total + 31) >> 5;
    if (nw > g_nbits) { free(g_bits); g_bits = malloc(nw * 4); g_nbits = nw; }
    memset(g_bits, 0, nw * 4);
    uint32_t sp2 = ((sp - 0x300) & ~0xFu) - 8;      /* pila para la prueba traducida, como si la llamara el original */
    uint32_t al = Q(A + 8); int alguno = 0;
    {   /* camino rápido si ninguna lista de A es también de B (si lo es, quitar de A cambia B a mitad del bucle) */
        int misma = 0;
        for (int li = 0; !misma; li++) { uint32_t L = Q(al + 8 * li); if (!L) break; for (int k = 0; k < nb; k++) if (Q(bl + 8 * k) == L) misma = 1; }
        if (!misma) { alguno = fase1_rapida(al, nb, bl, sp2); goto fase2; }
    }
    for (int li = 0;; li++) {
        uint32_t L = Q(al + 8 * li); if (!L) break;
        uint32_t it = Q(L + 8);
        int prev = 0, idx = I(it + 8);
        while (idx) {
            uint64_t objq = L64(it + 16 * idx); uint32_t obj = (uint32_t)objq; int next = I(it + 16 * idx + 8);
            if (!L64(obj + 0x28)) { S32(it + 16 * prev + 8, next); idx = next; continue; }
            int hay = 0, off = 0;
            for (int k = 0; k < nb; k++) {
                uint32_t BL = Q(bl + 8 * k), bit = Q(BL + 8);
                int bprev = 0, bi = I(bit + 8);
                while (bi) {
                    uint32_t bo = Q(bit + 16 * bi); int bn = I(bit + 16 * bi + 8);
                    uint32_t bcol = Q(bo + 0x28);
                    if (!L64(bo + 0x28)) { S32(bit + 16 * bprev + 8, bn); bi = bn; continue; }
                    if (objq != L64(bit + 16 * bi) &&
                        !(L32(bo + 0x18) & 0x4080) && !(L32(obj + 0x18) & 0x4082) && L64(obj + 0x10) == L64(bo + 0x10)) {
                        uint32_t acol = Q(obj + 0x28), pa = acol ? acol + 8 : 0;
                        if (HOOK_colision(bcol + 8, pa, pa, 0, sp2) & 0xff) {
                            alguno = hay = 1;
                            uint32_t b = (uint32_t)(off + bi - 1); g_bits[b >> 5] |= 1u << (b & 31);
                        }
                    }
                    bprev = bi; bi = bn;
                }
                off += I(BL + 0x10) - 1;
            }
            if (!hay) S32(it + 16 * prev + 8, next); else prev = idx;
            idx = next;
        }
    }
fase2:
    if (!alguno) return 0;
    int off = 0;
    for (int k = 0; k < nb; k++) {
        uint32_t BL = Q(bl + 8 * k), bit = Q(BL + 8);
        int prev = 0, idx = I(bit + 8);
        while (idx) {
            int next = I(bit + 16 * idx + 8); uint32_t b = (uint32_t)(off + idx - 1);
            if (!(g_bits[b >> 5] >> (b & 31) & 1)) S32(bit + 16 * prev + 8, next); else prev = idx;
            idx = next;
        }
        off += I(BL + 0x10) - 1;
    }
    return 1;
}
