/* Prueba de viabilidad (20-12-2026): ¿puede el VPK generar código ARM en la propia Vita y ejecutarlo?
 * Con ux0:data/esa/jitprueba*.txt, al arrancar: pide memoria ejecutable (sceKernelAllocMemBlockForVM, la que usan los
 * emuladores con recompilador dinámico), escribe una función ARM, la ejecuta y mide cuánta memoria así se puede pedir.
 * Sirve para decidir si el juego se puede traducir en la consola, sin paso en el PC. */
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <dirent.h>
#include <psp2/kernel/sysmem.h>
#include <psp2/kernel/processmgr.h>
#include "esa.h"

static int hay(const char *base) {
    DIR *d = opendir(ESA_DATA); if (!d) return 0; struct dirent *e; int r = 0; size_t n = strlen(base);
    while ((e = readdir(d))) if (!strncmp(e->d_name, base, n)) r = 1;
    closedir(d); return r;
}
void jit_prueba(void) {
    if (!hay("jitprueba")) return;
    esa_log("[jit] prueba de memoria ejecutable\n");
    /* 1) ¿cuánta memoria ejecutable se puede pedir? (de 64 MiB hacia abajo) */
    SceUID blk = -1; SceSize tam = 0;
    for (SceSize s = 64u << 20; s >= (1u << 20); s >>= 1) { blk = sceKernelAllocMemBlockForVM("esa_jit", s); if (blk >= 0) { tam = s; break; } esa_log("[jit]   %u MiB: error 0x%08x\n", s >> 20, blk); }
    if (blk < 0) { esa_log("[jit] RESULTADO: la Vita NO da memoria ejecutable a esta app [bloqueante]\n"); return; }
    void *base = NULL; sceKernelGetMemBlockBase(blk, &base);
    esa_log("[jit]   bloque ejecutable de %u MiB en %p\n", tam >> 20, base);
    /* 2) escribir una función ARM: r0 = r0 * 3 + 42 ; bx lr */
    static const uint32_t codigo[] = {
        0xE0800080u,   /* add r0, r0, r0, lsl #1   (r0 = r0*3) */
        0xE280002Au,   /* add r0, r0, #42 */
        0xE12FFF1Eu,   /* bx lr */
    };
    int r1 = sceKernelOpenVMDomain();
    memcpy(base, codigo, sizeof codigo);
    /* 3) escribir 8 MiB (como si fuera el código del juego) para medir la velocidad de escritura */
    uint64_t t0 = sceKernelGetProcessTimeWide();
    SceSize lleno = tam < (8u << 20) ? tam : (8u << 20);
    for (SceSize o = 64; o + 4 <= lleno; o += 4) ((uint32_t *)base)[o / 4] = 0xE1A00000u;   /* nop */
    uint64_t t1 = sceKernelGetProcessTimeWide();
    int r2 = sceKernelCloseVMDomain();
    int r3 = sceKernelSyncVMDomain(blk, base, lleno);
    int (*f)(int) = (int (*)(int))base;
    int v = f(10);                                   /* debe dar 72 */
    esa_log("[jit]   open %d, close %d, sync %d; escritura de %u MiB en %.1f ms\n", r1, r2, r3, lleno >> 20, (t1 - t0) / 1000.0);
    esa_log("[jit] RESULTADO: la funcion generada devolvio %d (esperado 72): %s\n", v, v == 72 ? "SE PUEDE EJECUTAR CODIGO GENERADO EN LA VITA" : "FALLO");
    sceKernelFreeMemBlock(blk);
}
