/* Backend de registro (descubrimiento): guarda los shaders y cuenta llamadas; no dibuja. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "esa.h"
#include "render.h"
static rtex_t bb; static int nframes, ndraws, nshaders;
static int bpp_of(int fmt) { return fmt == 28 || fmt == 50 ? 1 : (fmt == 23 || fmt == 25 || fmt == 26 || fmt == 51) ? 2 : 4; }
void r_init(int w, int h) { bb.w = w; bb.h = h; bb.fmt = 22; bb.bpp = 4; bb.rt = 1; esa_log("[render] init %dx%d\n", w, h); }
void r_present(void) { nframes++; if (nframes % 60 == 0) esa_log("[render] %d frames, %d draws\n", nframes, ndraws); ndraws = 0; }
rtex_t *r_backbuffer(void) { return &bb; }
rtex_t *r_tex_create(int w, int h, int fmt, int rt) { rtex_t *t = calloc(1, sizeof *t); t->w = w; t->h = h; t->fmt = fmt; t->rt = rt; t->bpp = bpp_of(fmt); t->refs = 1; t->pix = calloc(1, w * h * t->bpp + 16); return t; }
void r_tex_release(rtex_t *t) { (void)t; }
uint8_t *r_tex_lock(rtex_t *t) { return t->pix; }
void r_tex_unlock(rtex_t *t) { t->dirty = 1; }
void r_set_target(rtex_t *t) { (void)t; }
void r_clear(uint32_t c) { (void)c; }
void r_colorfill(rtex_t *t, int *r, uint32_t c) { (void)t; (void)r; (void)c; }
void r_stretch(rtex_t *s, int *sr, rtex_t *d, int *dr, int f) { (void)s; (void)sr; (void)d; (void)dr; (void)f; }
void r_set_transform(uint32_t w, const float *m) { (void)w; (void)m; }
void r_set_viewport(uint32_t x, uint32_t y, uint32_t w, uint32_t h) { (void)x; (void)y; (void)w; (void)h; }
void r_set_scissor(int l, int t, int r, int b) { (void)l; (void)t; (void)r; (void)b; }
void r_set_render_state(uint32_t s, uint32_t v) { static int seen[256]; if (s < 256 && !seen[s]++) esa_log("[render] RS %u = %u\n", s, v); }
void r_set_texture(uint32_t s, rtex_t *t) { (void)s; (void)t; }
void r_set_tss(uint32_t s, uint32_t t, uint32_t v) { static int seen[64]; if (t < 64 && !seen[t]++) esa_log("[render] TSS %u tipo %u = %u\n", s, t, v); }
void r_set_sampler(uint32_t s, uint32_t t, uint32_t v) { (void)s; (void)t; (void)v; }
void r_set_decl(void *d) { static int once; if (!once++) { uint8_t *e = d; for (int i = 0; e[8*i] != 0xff && i < 16; i++) esa_log("[render] decl: stream %u off %u tipo %u uso %u\n", e[8*i] | e[8*i+1] << 8, e[8*i+2] | e[8*i+3] << 8, e[8*i+4], e[8*i+6]); } }
void r_set_fvf(uint32_t f) { static int once; if (!once++) esa_log("[render] FVF 0x%x\n", f); }
void *r_shader_create(int ps, const void *code, uint32_t len) {
    char p[256]; snprintf(p, sizeof p, ESA_DATA "shader_%02d_%s.bin", nshaders++, ps ? "ps" : "vs");
    FILE *f = fopen(p, "wb"); if (f) { fwrite(code, 1, len, f); fclose(f); }
    esa_log("[render] shader %s %u bytes -> %s\n", ps ? "ps" : "vs", len, p);
    void *s = malloc(len); memcpy(s, code, len); return s;
}
void r_set_shader(int ps, void *s) { (void)ps; (void)s; }
void r_set_consts(int ps, uint32_t st, const float *v, uint32_t n) { (void)ps; (void)st; (void)v; (void)n; }
void r_draw(uint32_t p, uint32_t n, const void *v, uint32_t s, const void *i, int isz, uint32_t nv) { (void)p; (void)n; (void)v; (void)s; (void)i; (void)isz; (void)nv; ndraws++; }
void r_draw_base(uint32_t p, uint32_t n, const void *v, uint32_t s, const void *i, int isz, uint32_t nv, int b) { (void)b; r_draw(p, n, v, s, i, isz, nv); }
int r_shader_id(void *s) { (void)s; return -1; }
