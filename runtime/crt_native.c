/* Funciones de la CRT de MSVC sustituidas por nativas con resultado identico (tools/crt.tsv). */
#include <math.h>
#include "esa.h"
/* fmod(x, y): x en xmm0, y en xmm1, resultado en xmm0. IEEE define un unico resultado exacto. */
uint64_t CRT_fmod(uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, uint32_t sp) {
    UNUSED; g_x[0].fd[0] = fmod(g_x[0].fd[0], g_x[1].fd[0]); return 0;
}
/* memset/memcpy(memmove)/memcmp de la CRT (rva 0x562d50, 0x562530, 0x562c50): traducidas eran el bucle más caro de
   las salas con muchos objetos. rcx = destino, rdx = origen o byte, r8 = tamaño. */
#include <string.h>
uint64_t CRT_memset(uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, uint32_t sp) {
    UNUSED; memset(PTR(rcx), (int)(rdx & 0xff), (size_t)r8); return rcx;
}
uint64_t CRT_memmove(uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, uint32_t sp) {
    UNUSED; memmove(PTR(rcx), PTR(rdx), (size_t)r8); return rcx;
}
/* el original devuelve 0, 1 o -1 en eax (rax con la parte alta a 0), no la diferencia de bytes */
uint64_t CRT_memcmp(uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, uint32_t sp) {
    UNUSED; int c = memcmp(PTR(rcx), PTR(rdx), (size_t)r8);
    return c == 0 ? 0 : c < 0 ? 0xffffffffull : 1;
}
