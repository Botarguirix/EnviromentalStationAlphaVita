/* Modo hibrido de depuracion (solo PC x86-64, -DESA_HOST64): el mismo proceso puede ejecutar cada funcion
 * con el codigo original del juego (nativo) o con su traduccion, sobre la misma memoria (todo por debajo de 4 GB).
 *  ESA_NATIVE=all            todo el juego con el codigo original (ejecucion de referencia)
 *  ESA_NATIVE=rva,rva,...    esas funciones (y todo lo que llamen) con el codigo original
 * Las importaciones y SDL del codigo original van a las mismas funciones nativas del port mediante thunks ms_abi. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <malloc.h>
#include <sys/mman.h>
#include <asm/prctl.h>
#include <sys/syscall.h>
#include <unistd.h>
#include "esa.h"

extern const imp_t g_imps[];
extern const unsigned g_nimps;
uint8_t g_native_mask[0x900000 >> 4];
int g_native_all;

/* --- llamada al codigo original con la pila del juego */
uint64_t host64_call_native(uint32_t rva, uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, uint32_t sp) {
    uint64_t target = IMG + rva, ret;
    static __thread uint64_t saved;
    uint64_t newsp = (uint64_t)sp + 8;   /* tras el call, rsp = sp (casilla de retorno) */
    __asm__ volatile(
        "mov %%rsp, %[sv]\n\t"
        "mov %[ns], %%rsp\n\t"
        "movdqu 0(%[x]), %%xmm0\n\tmovdqu 16(%[x]), %%xmm1\n\tmovdqu 32(%[x]), %%xmm2\n\tmovdqu 48(%[x]), %%xmm3\n\t"
        "mov %[a], %%rcx\n\tmov %[b], %%rdx\n\tmov %[c], %%r8\n\tmov %[d], %%r9\n\t"
        "mov %[t], %%rax\n\t"
        "call *%%rax\n\t"
        "movdqu %%xmm0, 0(%[x])\n\t"
        "mov %[sv], %%rsp\n\t"
        : "=a"(ret), [sv] "+m"(saved)
        : [ns] "r"(newsp), [x] "r"(g_x), [a] "m"(rcx), [b] "m"(rdx), [c] "m"(r8), [d] "m"(r9), [t] "m"(target)
        : "rcx", "rdx", "r8", "r9", "r10", "r11", "xmm0", "xmm1", "xmm2", "xmm3", "xmm4", "xmm5", "memory");
    return ret;
}

/* --- thunks ms_abi: el codigo original llama a las importaciones y a SDL nativas */
#define NTH 1024
static fn_t th_fn[NTH];
#define TH(i) __attribute__((ms_abi, noinline)) static uint64_t th_##i(uint64_t a, uint64_t b, uint64_t c, uint64_t d) { \
    uint32_t sp = (uint32_t)(uintptr_t)__builtin_frame_address(0) + 8; return th_fn[i](a, b, c, d, sp); }
#define T10(n) TH(n##0) TH(n##1) TH(n##2) TH(n##3) TH(n##4) TH(n##5) TH(n##6) TH(n##7) TH(n##8) TH(n##9)
#define T100(n) T10(n##0) T10(n##1) T10(n##2) T10(n##3) T10(n##4) T10(n##5) T10(n##6) T10(n##7) T10(n##8) T10(n##9)
TH(0) TH(1) TH(2) TH(3) TH(4) TH(5) TH(6) TH(7) TH(8) TH(9) T10(1) T10(2) T10(3) T10(4) T10(5) T10(6) T10(7) T10(8) T10(9)
T100(1) T100(2) T100(3) T100(4) T100(5) T100(6) T100(7) T100(8) T100(9)
#define A10(n) th_##n##0, th_##n##1, th_##n##2, th_##n##3, th_##n##4, th_##n##5, th_##n##6, th_##n##7, th_##n##8, th_##n##9
#define A100(n) A10(n##0), A10(n##1), A10(n##2), A10(n##3), A10(n##4), A10(n##5), A10(n##6), A10(n##7), A10(n##8), A10(n##9)
typedef __attribute__((ms_abi)) uint64_t (*thf_t)(uint64_t, uint64_t, uint64_t, uint64_t);
static const thf_t TH_[1000] = { th_0, th_1, th_2, th_3, th_4, th_5, th_6, th_7, th_8, th_9, A10(1), A10(2), A10(3), A10(4), A10(5), A10(6), A10(7), A10(8), A10(9),
    A100(1), A100(2), A100(3), A100(4), A100(5), A100(6), A100(7), A100(8), A100(9) };
static int nth;
static uint64_t thunk_for(fn_t f) {
    for (int i = 0; i < nth; i++) if (th_fn[i] == f) return (uint64_t)(uintptr_t)TH_[i];
    if (nth >= 1000) { esa_log("[host64] sin thunks\n"); esa_exit(20); }
    th_fn[nth] = f; return (uint64_t)(uintptr_t)TH_[nth++];
}
uint64_t host64_thunk_addr(fn_t f) { return thunk_for(f); }
fn_t host64_thunk_fn(uint64_t a) {
    for (int i = 0; i < nth; i++) if ((uint64_t)(uintptr_t)TH_[i] == a) return th_fn[i];
    return 0;
}
/* jmp [rip+0]; .quad destino: sustituye una funcion del codigo original */
static void patch_jmp(uint32_t rva, uint64_t dst) {
    uint8_t *p = g_image + rva;
    p[0] = 0xff; p[1] = 0x25; memset(p + 2, 0, 4); memcpy(p + 6, &dst, 8);
}
typedef struct { uint32_t rva; fn_t fn; } repl_t;
extern const repl_t g_repl_tab[];
extern const unsigned g_nrepl;

void host64_early(void) { mallopt(M_MMAP_MAX, 0); mallopt(M_ARENA_MAX, 1); }   /* todo el heap por brk: direcciones bajas */
void host64_init(void) {
    mprotect(g_image, 0x900000, PROT_READ | PROT_WRITE | PROT_EXEC);
    for (unsigned i = 0; i < g_nimps; i++) if (g_imps[i].fn) S64(IMG + g_imps[i].slot, thunk_for(g_imps[i].fn));
    for (unsigned i = 0; i < g_nrepl; i++) patch_jmp(g_repl_tab[i].rva, thunk_for(g_repl_tab[i].fn));
    const char *n = getenv("ESA_NATIVE");
    if (n && !strcmp(n, "all")) g_native_all = 1;
    else while (n && *n) { unsigned v = strtoul(n, (char **)&n, 16); if (v < 0x900000) g_native_mask[v >> 4] = 1; if (*n == ',') n++; else break; }
    esa_log("[host64] modo hibrido: imagen en %p, %d thunks, nativo=%s\n", (void *)g_image, nth, getenv("ESA_NATIVE") ? getenv("ESA_NATIVE") : "-");
}
void host64_set_gs(uint32_t teb) { syscall(SYS_arch_prctl, ARCH_SET_GS, (unsigned long)teb); }
