/* Backend de la Vita: el D3D9 falso sobre vitaGL (tuberia fija: textura x color, sin compilar shaders propios).
 * Chowdren dibuja quads (2 triangulos) con posicion ya en espacio de recorte a un render target de 160x128 y
 * luego lo escala a la pantalla. Las texturas se suben a VRAM al desbloquearlas y se libera la copia en RAM. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vitaGL.h>
#include "esa.h"
#include "render.h"

static rtex_t bb, *tgt;
static int vpx, vpy, vpw, vph;
static uint32_t rs[256], samp[4][16];
static rtex_t *cur_tex;
static uint8_t *decl;
static int off_pos = 0, off_col = 8, off_uv = 12;
static uint64_t vram_bytes; static int ntex, draws_frame, frame;
static uint64_t t_frame0, t_draw_us;

/* Lote de sprites: los dibujos seguidos con el mismo estado (textura, filtro, repetición, mezcla) se juntan en un
   solo glDrawArrays de triángulos. Se vacía antes de cualquier cambio que afecte a lo ya acumulado (destino, viewport,
   scissor, borrado, textura subida o borrada, Present). El orden de dibujo no cambia: misma imagen, menos llamadas a
   vitaGL (en la sala 22-8 eran 358 por frame y DrawPrimitiveUP el 18 % del tiempo). */
#define MAXB 16384
static float bpos[MAXB * 2], buv[MAXB * 2]; static uint8_t bcol[MAXB * 4];
static int bn; static uint32_t bkey[12]; static int lotes_frame;
static uint64_t t_flush_us; static rtex_t *tex_vistas[256]; static int n_tex_vistas;
static int corte[16];   /* por qué se vació cada lote en el último frame: 0..11 = campo de la clave, 12 = lleno, 13 = otro (destino, scissor, borrado, textura, Present) */
static rtex_t *b_tex; static uint32_t b_samp[4], b_rs[8];
static void flush(void);
static int bpp_of(int fmt) { return fmt == 28 || fmt == 50 ? 1 : (fmt == 23 || fmt == 25 || fmt == 26 || fmt == 51) ? 2 : 4; }

void r_init(int w, int h) {
    static int done;
    if (!done) {
        done = 1;
        vglInitExtended(0, 960, 544, 0x1000000, SCE_GXM_MULTISAMPLE_NONE);
        /* Chowdren no limita los frames: en Windows lo hace Present con vsync. Sin esto iba a 627 fps. */
        vglWaitVblankStart(GL_TRUE);
        glMatrixMode(GL_PROJECTION); glLoadIdentity(); glMatrixMode(GL_MODELVIEW); glLoadIdentity();
        glEnableClientState(GL_VERTEX_ARRAY); glEnableClientState(GL_COLOR_ARRAY); glEnableClientState(GL_TEXTURE_COORD_ARRAY);
        glDisable(GL_DEPTH_TEST); glDisable(GL_CULL_FACE);
        glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    }
    bb.w = w; bb.h = h; bb.fmt = 22; bb.bpp = 4; bb.rt = 1; tgt = &bb;
    vpx = vpy = 0; vpw = w; vph = h;
    esa_log("[render] vitaGL %dx%d\n", w, h);
}
rtex_t *r_backbuffer(void) { return &bb; }

typedef struct { GLuint tex, fbo; int filt, wrapu, wrapv; } gtex_t;
rtex_t *r_tex_create(int w, int h, int fmt, int rt) { flush();
    rtex_t *t = calloc(1, sizeof *t); t->w = w; t->h = h; t->fmt = fmt; t->rt = rt; t->bpp = bpp_of(fmt); t->refs = 1;
    gtex_t *g = calloc(1, sizeof *g); t->gpu = g; g->filt = -1;
    glGenTextures(1, &g->tex); glBindTexture(GL_TEXTURE_2D, g->tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    vram_bytes += (uint64_t)w * h * 4; ntex++;
    if (rt) {
        glGenFramebuffers(1, &g->fbo); glBindFramebuffer(GL_FRAMEBUFFER, g->fbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g->tex, 0);
        glBindFramebuffer(GL_FRAMEBUFFER, tgt && tgt != &bb ? ((gtex_t *)tgt->gpu)->fbo : 0);
    }
    if (ntex % 1000 == 0) esa_log("[render] %d texturas, %.1f MiB de VRAM\n", ntex, vram_bytes / 1048576.0);
    return t;
}
void r_tex_release(rtex_t *t) { flush();
    if (!t || t == &bb || --t->refs > 0) return;
    gtex_t *g = t->gpu;
    if (g) { glDeleteTextures(1, &g->tex); if (g->fbo) glDeleteFramebuffers(1, &g->fbo); free(g); }
    vram_bytes -= (uint64_t)t->w * t->h * 4; ntex--;
    free(t->pix); free(t);
}
uint8_t *r_tex_lock(rtex_t *t) { if (!t->pix) t->pix = malloc((size_t)t->w * t->h * t->bpp + 16); return t->pix; }
void r_tex_unlock(rtex_t *t) { flush();
    gtex_t *g = t->gpu; if (!g || !t->pix) return;
    /* A8R8G8B8 de D3D (bytes B,G,R,A) -> RGBA */
    uint8_t *p = t->pix; size_t n = (size_t)t->w * t->h;
    for (size_t i = 0; i < n; i++) { uint8_t b = p[4 * i]; p[4 * i] = p[4 * i + 2]; p[4 * i + 2] = b; }
    glBindTexture(GL_TEXTURE_2D, g->tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, t->w, t->h, 0, GL_RGBA, GL_UNSIGNED_BYTE, p);
    free(t->pix); t->pix = NULL;
}
/* En D3D la fila 0 de un render target es la de arriba; en un FBO de GL, la de abajo. Al dibujar en un FBO
   se invierte la Y (posiciones, viewport, scissor) para que la textura quede como en D3D y, al estirarla
   a la pantalla, no salga de cabeza. En la pantalla (bb) no se invierte. */
static int flipy;
static void apply_target(void) { flush();
    flipy = tgt != &bb;
    glBindFramebuffer(GL_FRAMEBUFFER, flipy ? ((gtex_t *)tgt->gpu)->fbo : 0);
    if (flipy) glViewport(vpx, vpy, vpw, vph);
    else glViewport(vpx, tgt->h - vpy - vph, vpw, vph);   /* GL cuenta y desde abajo */
}
void r_set_target(rtex_t *t) { tgt = t ? t : &bb; vpx = vpy = 0; vpw = tgt->w; vph = tgt->h; apply_target(); }
void r_set_viewport(uint32_t x, uint32_t y, uint32_t w, uint32_t h) { vpx = x; vpy = y; vpw = w; vph = h; apply_target(); }
void r_set_scissor(int l, int t, int r, int b) { flush(); glScissor(l, flipy ? t : tgt->h - b, r - l, b - t); }
void r_clear(uint32_t c) { flush();
    glClearColor((c >> 16 & 255) / 255.f, (c >> 8 & 255) / 255.f, (c & 255) / 255.f, (c >> 24) / 255.f);
    glClear(GL_COLOR_BUFFER_BIT);
}
void r_colorfill(rtex_t *t, int *rc, uint32_t c) { (void)t; (void)rc; (void)c; }
void r_stretch(rtex_t *s, int *sr, rtex_t *d, int *dr, int f) { (void)s; (void)sr; (void)d; (void)dr; (void)f; }
void r_set_transform(uint32_t w, const float *m) { (void)w; (void)m; }
static GLenum gl_blend(uint32_t f) {
    switch (f) { case 1: return GL_ZERO; case 2: return GL_ONE; case 3: return GL_SRC_COLOR; case 4: return GL_ONE_MINUS_SRC_COLOR;
    case 5: return GL_SRC_ALPHA; case 6: return GL_ONE_MINUS_SRC_ALPHA; case 7: return GL_DST_ALPHA; case 8: return GL_ONE_MINUS_DST_ALPHA;
    case 9: return GL_DST_COLOR; case 10: return GL_ONE_MINUS_DST_COLOR; default: return GL_ONE; }
}
static GLenum gl_eq(uint32_t o) { return o == 2 ? GL_FUNC_SUBTRACT : o == 3 ? GL_FUNC_REVERSE_SUBTRACT : o == 4 ? GL_MIN : o == 5 ? GL_MAX : GL_FUNC_ADD; }
static void apply_blend(void) {
    if (!rs[27]) { glDisable(GL_BLEND); return; }
    glEnable(GL_BLEND);
    if (rs[206]) glBlendFuncSeparate(gl_blend(rs[19]), gl_blend(rs[20]), gl_blend(rs[207]), gl_blend(rs[208]));
    else glBlendFunc(gl_blend(rs[19]), gl_blend(rs[20]));
    if (rs[206]) glBlendEquationSeparate(gl_eq(rs[171]), gl_eq(rs[209])); else glBlendEquation(gl_eq(rs[171]));
}
void r_set_render_state(uint32_t st, uint32_t v) {
    if (st >= 256) return;
    rs[st] = v;
    if (st == 174) { flush(); if (v) glEnable(GL_SCISSOR_TEST); else glDisable(GL_SCISSOR_TEST); }
}
void r_set_texture(uint32_t s, rtex_t *t) { if (s == 0) cur_tex = t; }
void r_set_tss(uint32_t s, uint32_t t, uint32_t v) { (void)s; (void)t; (void)v; }
void r_set_sampler(uint32_t s, uint32_t t, uint32_t v) { if (s < 4 && t < 16) samp[s][t] = v; }
void r_set_decl(void *d) {
    decl = d;
    for (int i = 0; decl && decl[8 * i] != 0xff && i < 16; i++) {
        int off = decl[8 * i + 2] | decl[8 * i + 3] << 8, use = decl[8 * i + 6], ui = decl[8 * i + 7];
        if (use == 0) off_pos = off; else if (use == 10) off_col = off; else if (use == 5 && ui == 0) off_uv = off;
    }
}
void r_set_fvf(uint32_t f) { (void)f; }
void *r_shader_create(int ps, const void *code, uint32_t len) { (void)ps; (void)code; (void)len; return malloc(1); }
void r_set_shader(int ps, void *s) { (void)ps; (void)s; }
void r_set_consts(int ps, uint32_t st, const float *v, uint32_t n) { (void)ps; (void)st; (void)v; (void)n; }

static void bind_tex(void) {
    if (!cur_tex || !cur_tex->gpu) { glDisable(GL_TEXTURE_2D); return; }
    gtex_t *g = cur_tex->gpu;
    glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, g->tex);
    int lin = samp[0][5] == 2 || samp[0][6] == 2, wu = samp[0][1] == 3 ? GL_CLAMP_TO_EDGE : GL_REPEAT, wv = samp[0][2] == 3 ? GL_CLAMP_TO_EDGE : GL_REPEAT;
    if (g->filt != lin) { g->filt = lin; glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, lin ? GL_LINEAR : GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, lin ? GL_LINEAR : GL_NEAREST); }
    if (g->wrapu != wu) { g->wrapu = wu; glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wu); }
    if (g->wrapv != wv) { g->wrapv = wv; glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wv); }
}
#define MAXV 8192
static float vpos[MAXV * 2], vuv[MAXV * 2]; static uint8_t vcol[MAXV * 4];
static void flush(void) {
    if (!bn) return;
    uint64_t t0 = esa_ticks_us();
    /* dibujar con el estado con el que se acumuló el lote, no con el actual */
    rtex_t *ct = cur_tex; uint32_t s0[4] = { samp[0][1], samp[0][2], samp[0][5], samp[0][6] }, r0[8];
    static const int RI[8] = { 27, 19, 20, 206, 207, 208, 171, 209 };
    for (int i = 0; i < 8; i++) { r0[i] = rs[RI[i]]; rs[RI[i]] = b_rs[i]; }
    cur_tex = b_tex; samp[0][1] = b_samp[0]; samp[0][2] = b_samp[1]; samp[0][5] = b_samp[2]; samp[0][6] = b_samp[3];
    bind_tex(); apply_blend();
    cur_tex = ct; samp[0][1] = s0[0]; samp[0][2] = s0[1]; samp[0][5] = s0[2]; samp[0][6] = s0[3];
    for (int i = 0; i < 8; i++) rs[RI[i]] = r0[i];
    glVertexPointer(2, GL_FLOAT, 0, bpos); glTexCoordPointer(2, GL_FLOAT, 0, buv); glColorPointer(4, GL_UNSIGNED_BYTE, 0, bcol);
    glDrawArrays(GL_TRIANGLES, 0, bn);
    bn = 0; lotes_frame++; corte[13]++; { uint64_t d = esa_ticks_us() - t0; t_draw_us += d; t_flush_us += d; }
}
/* estado que usan bind_tex y apply_blend: si cambia, el lote se vacía antes de añadir */
static void clave(uint32_t *k) {
    gtex_t *g = cur_tex ? cur_tex->gpu : NULL;
    k[0] = (uint32_t)(uintptr_t)g; k[1] = samp[0][5] == 2 || samp[0][6] == 2; k[2] = samp[0][1] == 3; k[3] = samp[0][2] == 3;
    k[4] = rs[27]; k[5] = rs[19]; k[6] = rs[20]; k[7] = rs[206]; k[8] = rs[207]; k[9] = rs[208]; k[10] = rs[171]; k[11] = rs[209];
}
void r_draw_base(uint32_t prim, uint32_t npr, const void *verts, uint32_t stride, const void *idx, int isz, uint32_t nv, int base) {
    (void)nv;                                       /* sin reloj por dibujo: es una llamada al sistema (se mide al vaciar el lote) */
    int lin = prim >= 1 && prim <= 3;               /* puntos y líneas: sin lote */
    int n = prim == 1 ? npr : prim == 2 ? npr * 2 : prim == 3 ? npr + 1 : prim == 4 ? npr * 3 : npr + 2; if (n > MAXV) n = MAXV;
    if (lin || prim > 6) flush();
    int nt = prim == 4 ? n : (n >= 3 ? (n - 2) * 3 : 0);      /* vértices en triángulos */
    uint32_t k[12]; clave(k);
    if (!lin && prim <= 6 && bn && (memcmp(k, bkey, sizeof k) || bn + nt > MAXB)) {
        int c = 12; for (int i = 0; i < 12; i++) if (k[i] != bkey[i]) { c = i; break; }
        corte[c]++; corte[13]--;                     /* flush() suma 1 a "otro": se descuenta */
        flush();
    }
    if (frame % 600 == 599) { int ya = 0; for (int i = 0; i < n_tex_vistas; i++) if (tex_vistas[i] == cur_tex) { ya = 1; break; }
      if (!ya && n_tex_vistas < 256) tex_vistas[n_tex_vistas++] = cur_tex; }   /* solo en el frame que va al registro */
    if (!bn) {                                       /* estado del lote nuevo */
        memcpy(bkey, k, sizeof k); b_tex = cur_tex;
        b_samp[0] = samp[0][1]; b_samp[1] = samp[0][2]; b_samp[2] = samp[0][5]; b_samp[3] = samp[0][6];
        b_rs[0] = rs[27]; b_rs[1] = rs[19]; b_rs[2] = rs[20]; b_rs[3] = rs[206]; b_rs[4] = rs[207]; b_rs[5] = rs[208]; b_rs[6] = rs[171]; b_rs[7] = rs[209];
    }
    const uint8_t *vb = verts;
    /* centro de pixel de D3D9 (enteros) frente a GL (+0.5): medio pixel en espacio de recorte */
    float hx = 1.f / vpw, hy = 1.f / vph;
    for (int i = 0; i < n; i++) {
        int kk = idx ? (isz == 2 ? ((const uint16_t *)idx)[i] : (int)((const uint32_t *)idx)[i]) + base : i;
        const uint8_t *p = vb + (size_t)kk * stride;
        float x, y; memcpy(&x, p + off_pos, 4); memcpy(&y, p + off_pos + 4, 4);
        vpos[2 * i] = x + hx; vpos[2 * i + 1] = flipy ? hy - y : y - hy;
        memcpy(&vuv[2 * i], p + off_uv, 8);
        vcol[4 * i] = p[off_col + 2]; vcol[4 * i + 1] = p[off_col + 1]; vcol[4 * i + 2] = p[off_col]; vcol[4 * i + 3] = p[off_col + 3];
    }
    if (lin || prim > 6) {
        bind_tex(); apply_blend();
        glVertexPointer(2, GL_FLOAT, 0, vpos); glTexCoordPointer(2, GL_FLOAT, 0, vuv); glColorPointer(4, GL_UNSIGNED_BYTE, 0, vcol);
        glDrawArrays(prim == 1 ? GL_POINTS : prim == 2 ? GL_LINES : prim == 3 ? GL_LINE_STRIP : GL_TRIANGLES, 0, n);
        draws_frame++; lotes_frame++; return;
    }
    /* a triángulos: lista tal cual; tira (i, i+1, i+2) con el orden alterno de GL; abanico (0, i+1, i+2) */
    for (int tri = 0, m = prim == 4 ? n / 3 : n - 2; tri < m; tri++) {
        int v3[3];
        if (prim == 4) { v3[0] = 3 * tri; v3[1] = 3 * tri + 1; v3[2] = 3 * tri + 2; }
        else if (prim == 5) { if (tri & 1) { v3[0] = tri + 1; v3[1] = tri; } else { v3[0] = tri; v3[1] = tri + 1; } v3[2] = tri + 2; }
        else { v3[0] = 0; v3[1] = tri + 1; v3[2] = tri + 2; }
        for (int c = 0; c < 3; c++) {
            int s = v3[c];
            bpos[2 * bn] = vpos[2 * s]; bpos[2 * bn + 1] = vpos[2 * s + 1];
            buv[2 * bn] = vuv[2 * s]; buv[2 * bn + 1] = vuv[2 * s + 1];
            memcpy(&bcol[4 * bn], &vcol[4 * s], 4); bn++;
        }
    }
    draws_frame++;
}
void r_draw(uint32_t prim, uint32_t npr, const void *verts, uint32_t stride, const void *idx, int isz, uint32_t nv) {
    r_draw_base(prim, npr, verts, stride, idx, isz, nv, 0);
}
extern void esa_frame_stats(uint64_t frame_us, uint64_t draw_us, int draws, uint64_t vram);
void r_present(void) {
    uint64_t t = esa_ticks_us();
#if defined(X64_PROF) && defined(__vita__)
    { extern cpu_t *g_main_cpu; if (g_main_cpu) g_main_cpu->prof = 1; }   /* perfil: rva 1 = Present (vitaGL + espera del vsync) */
#endif
    flush();
    vglSwapBuffers(GL_FALSE);
    frame++;
    esa_frame_stats(t - t_frame0, t_draw_us, draws_frame, vram_bytes);
    if (frame % 600 == 0) esa_log("[dibujo] %d dibujos de D3D9 en %d lotes de vitaGL en el ultimo frame; cortes: textura %d, filtro %d, repeticion %d/%d, mezcla %d/%d/%d/%d/%d/%d/%d/%d, lleno %d, otro %d\n",
        draws_frame, lotes_frame, corte[0], corte[1], corte[2], corte[3], corte[4], corte[5], corte[6], corte[7], corte[8], corte[9], corte[10], corte[11], corte[12], corte[13]);
    if (frame % 600 == 0) {
        int peq = 0, rt = 0; char tl[300]; int o = 0;
        for (int i = 0; i < n_tex_vistas; i++) { rtex_t *x = tex_vistas[i]; if (!x) continue; if (x->rt) rt++; if (x->w <= 256 && x->h <= 256) peq++;
            if (o < 250) o += snprintf(tl + o, sizeof tl - o, " %dx%d%s", x->w, x->h, x->rt ? "rt" : ""); }
        esa_log("[dibujo] %d texturas distintas (%d de <=256, %d destinos); vitaGL %.2f ms del dibujo; tamaños:%s\n", n_tex_vistas, peq, rt, t_flush_us / 1000.0, n_tex_vistas ? tl : "");
    }
    memset(corte, 0, sizeof corte); n_tex_vistas = 0; t_flush_us = 0;
    t_frame0 = esa_ticks_us(); t_draw_us = 0; draws_frame = 0; lotes_frame = 0;
}
