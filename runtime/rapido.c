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
