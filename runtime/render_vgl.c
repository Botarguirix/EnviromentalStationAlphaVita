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
static int off_pos = 0, off_col = 8, off_uv = 12, off_uv1 = -1;
static rtex_t *cur_tex1;                 /* textura de la unidad 1 (fondo del efecto de distorsión) */
static float psc[32][4];                 /* constantes del sombreador de píxeles */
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
/* StretchRect: copia un rectángulo de un destino de dibujo a otra superficie. ESA lo usa para copiar la sala ya dibujada
   a la textura de fondo del efecto de distorsión (pantanos, agua). Sin esto se veía el mapa de distorsión (franjas verde
   oliva). Mismo tamaño: glCopyTexSubImage2D desde el FBO de origen (las texturas de FBO guardan la fila 0 arriba, como D3D). */
void r_stretch(rtex_t *s, int *sr, rtex_t *d, int *dr, int f) {
    (void)f; flush();
    if (!s || !d || !d->gpu || s == d) return;
    int sx = sr ? sr[0] : 0, sy = sr ? sr[1] : 0, sw = sr ? sr[2] - sr[0] : s->w, sh = sr ? sr[3] - sr[1] : s->h;
    int dx = dr ? dr[0] : 0, dy = dr ? dr[1] : 0, dw = dr ? dr[2] - dr[0] : d->w, dh = dr ? dr[3] - dr[1] : d->h;
    static int nl; if (nl++ < 6) esa_log("[render] StretchRect %dx%d%s (%d,%d %dx%d) -> %dx%d (%d,%d %dx%d)\n", s->w, s->h, s == &bb ? " pantalla" : "", sx, sy, sw, sh, d->w, d->h, dx, dy, dw, dh);
    if (sw != dw || sh != dh) { static int ne; if (ne++ < 4) esa_log("[render] StretchRect con escala: sin implementar\n"); return; }
    GLuint fb = s == &bb ? 0 : ((gtex_t *)s->gpu)->fbo;
    glBindFramebuffer(GL_FRAMEBUFFER, fb);
    glBindTexture(GL_TEXTURE_2D, ((gtex_t *)d->gpu)->tex);
    if (s == &bb) glCopyTexSubImage2D(GL_TEXTURE_2D, 0, dx, dy, sx, s->h - sy - sh, sw, sh);
    else glCopyTexSubImage2D(GL_TEXTURE_2D, 0, dx, dy, sx, sy, sw, sh);
    apply_target();                                  /* vuelve al destino actual */
}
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
void r_set_texture(uint32_t s, rtex_t *t) { if (s == 0) cur_tex = t; else if (s == 1) { flush(); cur_tex1 = t; } }
void r_set_tss(uint32_t s, uint32_t t, uint32_t v) { (void)s; (void)t; (void)v; }
void r_set_sampler(uint32_t s, uint32_t t, uint32_t v) { if (s < 4 && t < 16) samp[s][t] = v; }
void r_set_decl(void *d) {
    decl = d; off_uv1 = -1;
    for (int i = 0; decl && decl[8 * i] != 0xff && i < 16; i++) {
        int off = decl[8 * i + 2] | decl[8 * i + 3] << 8, use = decl[8 * i + 6], ui = decl[8 * i + 7];
        if (use == 0) off_pos = off; else if (use == 10) off_col = off; else if (use == 5 && ui == 0) off_uv = off; else if (use == 5 && ui == 1) off_uv1 = off;
    }
}
void r_set_fvf(uint32_t f) { (void)f; }
/* sombreadores de D3D9: de momento se guardan (número y código) para poder identificarlos y, más adelante, emularlos */
typedef struct { int ps, id, tipo; uint32_t len; uint8_t *code; } sh_t;   /* tipo: 0 textura x color, 1 distorsión, -1 desconocido */
static sh_t *cur_ps;
int r_shader_id(void *s) { return s ? ((sh_t *)s)->id : -1; }
void *r_shader_create(int ps, const void *code, uint32_t len) {
    static int n[2]; sh_t *s = calloc(1, sizeof *s); s->ps = ps; s->id = n[ps != 0]++; s->len = len;
    s->code = malloc(len ? len : 1); if (len) memcpy(s->code, code, len);
    /* se reconocen por la tabla de constantes de HLSL (nombres) y el tamaño; el código de cada uno está en d3d9.c/RUNTIME */
    int tiene(const char *n) { size_t l = strlen(n); for (uint32_t i = 0; i + l <= len; i++) if (!memcmp(s->code + i, n, l)) return 1; return 0; }
    if (!ps) s->tipo = 0;
    else if (len == 612 && tiene("_background_texture") && tiene("_backtex_offset") && tiene("_texture_size") && tiene("_width") && tiene("_height")) s->tipo = 1;
    else if (len == 208 && tiene("_texture") && !tiene("_background_texture")) s->tipo = 0;
    else { s->tipo = -1; esa_log("[render] sombreador de pixeles %d desconocido (%u bytes): se dibuja como textura x color\n", s->id, len); }
    if (ps) esa_log("[render] sombreador de pixeles %d: %s\n", s->id, s->tipo == 1 ? "distorsion (fondo desplazado)" : s->tipo == 0 ? "textura x color" : "desconocido");
    return s;
}
void r_set_shader(int ps, void *s) { if (ps) { if (s != cur_ps) flush(); cur_ps = s; } }
void r_set_consts(int ps, uint32_t st, const float *v, uint32_t n) { if (!ps) return; flush(); for (uint32_t i = 0; i < n && st + i < 32; i++) memcpy(psc[st + i], v + 4 * i, 16); }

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
/* Sombreador de distorsión de ESA (ps_3_0, 612 bytes), traducido instrucción a instrucción:
 *   def c0 (-0.5, 0, 0, 0)          mov r0.xy, c5           mul r0.x, r0.x, c6.x      texld r1, v0, s0
 *   add r0.zw, r1.xy, c0.x          dp2add r1.x, r0.x, r0.z, c0.y   (= 2*r0.x*r0.z)
 *   mul r0.x, r0.y, c4.x            dp2add r1.y, r0.x, r0.w, c0.y   add r0.xy, r1, v1
 *   mad r0.xy, r0, c3.zw, c3.xy     texld oC0, r0, s1
 * c3 = _backtex_offset, c4 = _height, c5 = _texture_size, c6 = _width; s0 = _texture (mapa de distorsión, el sprite),
 * s1 = _background_texture (la sala copiada con StretchRect). El color del vértice no se usa. */
static GLuint prog_dist; static GLint u_c3, u_c4, u_c5, u_c6, u_s0, u_s1;
static float vuv1[MAXV * 2];
static GLuint compila(GLenum tipo, const char *src) {
    GLuint s = glCreateShader(tipo); glShaderSource(s, 1, &src, NULL); glCompileShader(s);
    GLint ok = 0; glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) { char b[512] = ""; glGetShaderInfoLog(s, sizeof b, NULL, b); esa_log("[render] sombreador GLSL no compila: %s\n", b); }
    return s;
}
static int prepara_distorsion(void) {
    if (prog_dist) return prog_dist != (GLuint)-1;
    const char *vs = "attribute vec2 p; attribute vec2 t0; attribute vec2 t1; varying vec2 v0; varying vec2 v1;\n"
                     "void main() { gl_Position = vec4(p, 0.0, 1.0); v0 = t0; v1 = t1; }\n";
    const char *fs = "uniform sampler2D s0; uniform sampler2D s1; uniform vec4 c3; uniform vec4 c4; uniform vec4 c5; uniform vec4 c6;\n"
                     "varying vec2 v0; varying vec2 v1;\n"
                     "void main() { vec4 r1 = texture2D(s0, v0); vec2 k = vec2(c5.x * c6.x, c5.y * c4.x);\n"
                     "  vec2 d = 2.0 * k * (r1.xy - 0.5); vec2 uv = (d + v1) * c3.zw + c3.xy; gl_FragColor = texture2D(s1, uv); }\n";
    GLuint p = glCreateProgram();
    glAttachShader(p, compila(GL_VERTEX_SHADER, vs)); glAttachShader(p, compila(GL_FRAGMENT_SHADER, fs));
    glBindAttribLocation(p, 0, "p"); glBindAttribLocation(p, 1, "t0"); glBindAttribLocation(p, 2, "t1");
    glLinkProgram(p); GLint ok = 0; glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) { esa_log("[render] programa de distorsion no enlaza: se dibuja sin efecto\n"); prog_dist = (GLuint)-1; return 0; }
    prog_dist = p;
    u_c3 = glGetUniformLocation(p, "c3"); u_c4 = glGetUniformLocation(p, "c4"); u_c5 = glGetUniformLocation(p, "c5"); u_c6 = glGetUniformLocation(p, "c6");
    u_s0 = glGetUniformLocation(p, "s0"); u_s1 = glGetUniformLocation(p, "s1");
    esa_log("[render] programa de distorsion listo\n");
    return 1;
}
static void dibuja_distorsion(int prim, int n) {
    static int nl; if (nl++ < 3) esa_log("[render] dibujo con distorsion: %d vertices, fondo %dx%d, c3 %.3f %.3f %.3f %.3f c4 %.1f c5 %.4f %.4f c6 %.1f\n",
        n, cur_tex1 ? cur_tex1->w : 0, cur_tex1 ? cur_tex1->h : 0, psc[3][0], psc[3][1], psc[3][2], psc[3][3], psc[4][0], psc[5][0], psc[5][1], psc[6][0]);
    apply_blend();
    glUseProgram(prog_dist);
    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, cur_tex1 && cur_tex1->gpu ? ((gtex_t *)cur_tex1->gpu)->tex : 0);
    glActiveTexture(GL_TEXTURE0); bind_tex();
    glUniform1i(u_s0, 0); glUniform1i(u_s1, 1);
    glUniform4fv(u_c3, 1, psc[3]); glUniform4fv(u_c4, 1, psc[4]); glUniform4fv(u_c5, 1, psc[5]); glUniform4fv(u_c6, 1, psc[6]);
    glEnableVertexAttribArray(0); glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, vpos);
    glEnableVertexAttribArray(1); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 0, vuv);
    glEnableVertexAttribArray(2); glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 0, vuv1);
    glDrawArrays(prim == 5 ? GL_TRIANGLE_STRIP : prim == 6 ? GL_TRIANGLE_FAN : GL_TRIANGLES, 0, n);
    glDisableVertexAttribArray(0); glDisableVertexAttribArray(1); glDisableVertexAttribArray(2);
    glUseProgram(0);
    lotes_frame++;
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
    { extern int d3d_trazando(void);
      if (d3d_trazando()) {
        float y0 = vpos[1], y1 = vpos[1], u0 = vuv[0], u1 = vuv[0], v0 = vuv[1], v1 = vuv[1];
        for (int i = 1; i < n; i++) { if (vpos[2*i+1] < y0) y0 = vpos[2*i+1]; if (vpos[2*i+1] > y1) y1 = vpos[2*i+1];
            if (vuv[2*i] < u0) u0 = vuv[2*i]; if (vuv[2*i] > u1) u1 = vuv[2*i]; if (vuv[2*i+1] < v0) v0 = vuv[2*i+1]; if (vuv[2*i+1] > v1) v1 = vuv[2*i+1]; }
        /* orden: ¿la v crece con la y de pantalla? (sprite derecho en D3D: y hacia abajo y v hacia abajo) */
        int iy = 0, iY = 0; for (int i = 1; i < n; i++) { if (vpos[2*i+1] < vpos[2*iy+1]) iy = i; if (vpos[2*i+1] > vpos[2*iY+1]) iY = i; }
        esa_log("[d3d]   textura %p %dx%d%s, destino %s, y %.3f..%.3f, u %.3f..%.3f, v %.3f..%.3f, v en y alta %.3f / y baja %.3f\n",
            (void *)cur_tex, cur_tex ? cur_tex->w : 0, cur_tex ? cur_tex->h : 0, cur_tex && cur_tex->rt ? " (destino)" : "", flipy ? "FBO" : "pantalla",
            y0, y1, u0, u1, v0, v1, vuv[2*iY+1], vuv[2*iy+1]);
      } }
    if (cur_ps && cur_ps->tipo == 1 && !lin && prim >= 4 && prim <= 6 && prepara_distorsion()) {
        flush();
        for (int i = 0; i < n; i++) {
            int kk = idx ? (isz == 2 ? ((const uint16_t *)idx)[i] : (int)((const uint32_t *)idx)[i]) + base : i;
            const uint8_t *p = vb + (size_t)kk * stride;
            if (off_uv1 >= 0) memcpy(&vuv1[2 * i], p + off_uv1, 8); else { vuv1[2 * i] = vuv[2 * i]; vuv1[2 * i + 1] = vuv[2 * i + 1]; }
        }
        dibuja_distorsion(prim, n); draws_frame++; return;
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
#ifdef __vita__
    { extern void overlay_draw(void); extern void overlay_menu_si_pedido(void); overlay_draw(); overlay_menu_si_pedido(); apply_target(); }
#endif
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
