/* Ganchos de depuracion del arnes (tools/hooks.tsv): observan funciones traducidas y llaman a la original. */
#include <string.h>
#include "esa.h"
#include "protos.h"
/* luaD_throw(L, errcode): muestra el mensaje de error de Lua 5.3 (L->top - 1, TString + 0x18) */
uint64_t HOOK_luaD_throw(uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, uint32_t sp) {
    uint32_t L = (uint32_t)rcx, top = (uint32_t)L64(L + 0x10);
    uint32_t tv = top - 16; uint32_t tt = L32(tv + 8);
    if ((tt & 0x0f) == 4) esa_log("[lua] error %d: %s\n", (int)rdx, (const char *)PTR(L64(tv) + 0x18));
    else esa_log("[lua] error %d (valor de tipo %u)\n", (int)rdx, tt);
    return F_43c560_orig(rcx, rdx, r8, r9, sp);
}
/* start_decoder de stb_vorbis: valor devuelto y f->error (+0x88) */
uint64_t HOOK_start_decoder(uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, uint32_t sp) {
    uint64_t r = F_84a00_orig(rcx, rdx, r8, r9, sp);
    esa_log("[vorbis] start_decoder -> %d, error %d (+0x8c %d)\n", (int)r, (int)L32((uint32_t)rcx + 0x88), (int)L32((uint32_t)rcx + 0x8c));
    return r;
}
