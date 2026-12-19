/* Comun del runtime nativo de ESA (Vita y arnes de PC). */
#pragma once
#include <stdint.h>
#include <stddef.h>
#include "x64rt.h"

#ifdef __vita__
#define ESA_DATA "ux0:data/esa/"
#else
#define ESA_DATA "./esa_data/"
#endif

void esa_log(const char *fmt, ...);
__attribute__((noreturn)) void esa_exit(int code);
uint64_t esa_ticks_us(void);
void esa_missing_import(const char *n);

/* argumentos de pila del convenio Win64: el 5.o esta en [rsp+0x28] (rsp = el de la entrada, con la direccion de retorno) */
#define ARG(n) L64(sp + 8 + 8 * (n - 1))
#define IMP(name) uint64_t imp_##name(uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, uint32_t sp)
#define NATIVE(name) uint64_t nat_##name(uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, uint32_t sp)
#define UNUSED (void)rcx; (void)rdx; (void)r8; (void)r9; (void)sp

/* cadenas del juego */
static inline const char *GSTR(uint64_t p) { return (const char *)PTR(p); }
size_t w_len(uint64_t p);
void w_to_utf8(uint64_t p, char *out, size_t n);
void utf8_to_w(const char *s, uint64_t out, size_t nchars);
void esa_path(const char *in, char *out, size_t n);   /* ruta de Windows del juego -> ruta local */

/* funciones nativas pedidas por nombre (GetProcAddress / SDL_LoadFunction) */
typedef struct { const char *name; fn_t fn; } native_t;
uint64_t esa_native_addr(const char *module, const char *name);  /* 0 si no existe */
fn_t esa_native_fn(uint32_t fake);
fn_t esa_native_fn_quiza(uint32_t fake);   /* 0 si no existe */
#define NATFAKE 0xFFE00000u

/* objetos COM falsos: vtable de direcciones falsas */
uint64_t esa_make_vtbl(const fn_t *fns, int n);

/* hilos */
uint32_t x64_new_teb(void);
uint32_t esa_new_stack(uint32_t size);
void x64_set_teb(uint32_t teb);
