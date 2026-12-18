/* Interfaz de dibujo debajo del D3D9 falso. Backends: render_soft.c (PC, por software, capturas PNG)
 * y render_vgl.c (Vita, vitaGL). */
#pragma once
#include <stdint.h>
#define PLAT_W_R 960
#define PLAT_H_R 544
typedef struct rtex { int w, h, fmt, bpp, rt, refs; uint8_t *pix; void *gpu; int dirty; } rtex_t;
void r_init(int w, int h);
void r_present(void);
rtex_t *r_backbuffer(void);
rtex_t *r_tex_create(int w, int h, int fmt, int rt);
void r_tex_release(rtex_t *t);
uint8_t *r_tex_lock(rtex_t *t);
void r_tex_unlock(rtex_t *t);
void r_set_target(rtex_t *t);
void r_clear(uint32_t argb);
void r_colorfill(rtex_t *t, int *rect, uint32_t argb);
void r_stretch(rtex_t *src, int *srect, rtex_t *dst, int *drect, int filter);
void r_set_transform(uint32_t which, const float *m);
void r_set_viewport(uint32_t x, uint32_t y, uint32_t w, uint32_t h);
void r_set_scissor(int l, int t, int r, int b);
void r_set_render_state(uint32_t st, uint32_t v);
void r_set_texture(uint32_t stage, rtex_t *t);
void r_set_tss(uint32_t stage, uint32_t type, uint32_t v);
void r_set_sampler(uint32_t stage, uint32_t type, uint32_t v);
void r_set_decl(void *decl);
void r_set_fvf(uint32_t fvf);
void *r_shader_create(int ps, const void *code, uint32_t len);
void r_set_shader(int ps, void *sh);
void r_set_consts(int ps, uint32_t start, const float *v, uint32_t count);
void r_draw(uint32_t prim, uint32_t nprim, const void *verts, uint32_t stride, const void *idx, int isz, uint32_t nv);
void r_draw_base(uint32_t prim, uint32_t nprim, const void *verts, uint32_t stride, const void *idx, int isz, uint32_t nv, int base);
