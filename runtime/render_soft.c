/* Renderizador por software del arnes de PC: el mismo trabajo que hara vitaGL en la Vita, para ver capturas.
 * Soporta lo que usa Chowdren: triangulos con posicion ya en espacio de recorte, color x textura, mezcla
 * alfa separada, viewport, scissor, render targets. Capturas PNG con ESA_SHOT="frame,frame,..." o ESA_SHOT_EVERY=N. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include "esa.h"
#include "render.h"

static rtex_t bb, *tgt;
static int frame;
int g_frames;
static int vpx, vpy, vpw, vph, sc_on, scl, sct, scr, scb;
static uint32_t rs[256], samp[4][16];
static rtex_t *tex[8];
static uint8_t *decl; static int nshaders;
static uint64_t g_shot_mask; static int g_shot_every;

static int bpp_of(int fmt) { return fmt == 28 || fmt == 50 ? 1 : (fmt == 23 || fmt == 25 || fmt == 26 || fmt == 51) ? 2 : 4; }
void r_init(int w, int h) {
    free(bb.pix); bb.w = w; bb.h = h; bb.fmt = 22; bb.bpp = 4; bb.rt = 1; bb.pix = calloc(1, w * h * 4);
    tgt = &bb; vpx = vpy = 0; vpw = w; vph = h;
    const char *s = getenv("ESA_SHOT_EVERY"); g_shot_every = s ? atoi(s) : 0;
    esa_log("[render] software %dx%d\n", w, h);
}
rtex_t *r_backbuffer(void) { return &bb; }
rtex_t *r_tex_create(int w, int h, int fmt, int rt) {
    rtex_t *t = calloc(1, sizeof *t); t->w = w; t->h = h; t->fmt = fmt; t->rt = rt; t->bpp = bpp_of(fmt); t->refs = 1;
    t->pix = calloc(1, (size_t)w * h * t->bpp + 16);
    if (!t->pix) { esa_log("[ERROR] textura %dx%d sin memoria [RAM-bound]\n", w, h); free(t); return NULL; }
    return t;
}
void r_tex_release(rtex_t *t) { if (t && t != &bb && --t->refs <= 0) { free(t->pix); free(t); } }
uint8_t *r_tex_lock(rtex_t *t) { return t->pix; }
void r_tex_unlock(rtex_t *t) { t->dirty = 1; }
void r_set_target(rtex_t *t) { tgt = t ? t : &bb; vpx = vpy = 0; vpw = tgt->w; vph = tgt->h; }

static void fill(rtex_t *t, int *rc, uint32_t c) {
    int x0 = rc ? rc[0] : 0, y0 = rc ? rc[1] : 0, x1 = rc ? rc[2] : t->w, y1 = rc ? rc[3] : t->h;
    for (int y = y0; y < y1 && y < t->h; y++) for (int x = x0; x < x1 && x < t->w; x++) memcpy(t->pix + (y * t->w + x) * 4, &c, 4);
}
void r_clear(uint32_t c) {
    int rc[4] = { vpx, vpy, vpx + vpw, vpy + vph };
    if (rs[174]) { rc[0] = scl > rc[0] ? scl : rc[0]; rc[1] = sct > rc[1] ? sct : rc[1]; rc[2] = scr < rc[2] ? scr : rc[2]; rc[3] = scb < rc[3] ? scb : rc[3]; }
    fill(tgt, rc, c);
}
void r_colorfill(rtex_t *t, int *rc, uint32_t c) { if (t) fill(t, rc, c); }
void r_stretch(rtex_t *s, int *sr, rtex_t *d, int *dr, int f) {
    (void)f; if (!s || !d) return;
    int sx0 = sr ? sr[0] : 0, sy0 = sr ? sr[1] : 0, sw = (sr ? sr[2] : s->w) - sx0, sh = (sr ? sr[3] : s->h) - sy0;
    int dx0 = dr ? dr[0] : 0, dy0 = dr ? dr[1] : 0, dw = (dr ? dr[2] : d->w) - dx0, dh = (dr ? dr[3] : d->h) - dy0;
    for (int y = 0; y < dh; y++) for (int x = 0; x < dw; x++)
        memcpy(d->pix + ((dy0 + y) * d->w + dx0 + x) * 4, s->pix + ((sy0 + y * sh / dh) * s->w + sx0 + x * sw / dw) * 4, 4);
}
void r_set_transform(uint32_t w, const float *m) { (void)w; (void)m; }
void r_set_viewport(uint32_t x, uint32_t y, uint32_t w, uint32_t h) { vpx = x; vpy = y; vpw = w; vph = h; }
void r_set_scissor(int l, int t, int r, int b) { scl = l; sct = t; scr = r; scb = b; }
void r_set_render_state(uint32_t st, uint32_t v) { if (st < 256) rs[st] = v; (void)sc_on; }
void r_set_texture(uint32_t s, rtex_t *t) { if (s < 8) tex[s] = t; }
void r_set_tss(uint32_t s, uint32_t t, uint32_t v) { (void)s; (void)t; (void)v; }
void r_set_sampler(uint32_t s, uint32_t t, uint32_t v) { if (s < 4 && t < 16) samp[s][t] = v; }
void r_set_decl(void *d) { decl = d; }
void r_set_fvf(uint32_t f) { (void)f; }
void *r_shader_create(int ps, const void *code, uint32_t len) {
    char p[256]; snprintf(p, sizeof p, ESA_DATA "shader_%02d_%s.bin", nshaders++, ps ? "ps" : "vs");
    FILE *f = fopen(p, "wb"); if (f) { fwrite(code, 1, len, f); fclose(f); }
    void *s = malloc(len); memcpy(s, code, len); return s;
}
void r_set_shader(int ps, void *s) { (void)ps; (void)s; }
void r_set_consts(int ps, uint32_t st, const float *v, uint32_t n) { (void)ps; (void)st; (void)v; (void)n; }

/* ---- rasterizado */
typedef struct { float x, y, u, v, c[4]; } vtx_t;
static int off_pos = 0, off_col = 8, off_uv = 12;
static void decl_offsets(void) {
    if (!decl) return;
    for (int i = 0; decl[8 * i] != 0xff && i < 16; i++) {
        int off = decl[8 * i + 2] | decl[8 * i + 3] << 8, use = decl[8 * i + 6], ui = decl[8 * i + 7];
        if (use == 0) off_pos = off; else if (use == 10) off_col = off; else if (use == 5 && ui == 0) off_uv = off;
    }
}
static void fetch(const uint8_t *p, vtx_t *v) {
    float px, py; memcpy(&px, p + off_pos, 4); memcpy(&py, p + off_pos + 4, 4);
    v->x = (px + 1.f) * 0.5f * vpw + vpx; v->y = (1.f - py) * 0.5f * vph + vpy;
    memcpy(&v->u, p + off_uv, 4); memcpy(&v->v, p + off_uv + 4, 4);
    uint32_t c; memcpy(&c, p + off_col, 4);
    v->c[0] = (c >> 16 & 255) / 255.f; v->c[1] = (c >> 8 & 255) / 255.f; v->c[2] = (c & 255) / 255.f; v->c[3] = (c >> 24) / 255.f;
}
static void sample(rtex_t *t, float u, float v, float *o) {
    if (!t) { o[0] = o[1] = o[2] = o[3] = 1.f; return; }
    int lin = samp[0][6] == 2 || samp[0][5] == 2;
    float fx = u * t->w - (lin ? .5f : 0), fy = v * t->h - (lin ? .5f : 0);
    int wrapu = samp[0][1] != 3, wrapv = samp[0][2] != 3;
    int n = lin ? 2 : 1; float acc[4] = {0}, tot = 0;
    int ix = (int)floorf(fx), iy = (int)floorf(fy); float ax = fx - ix, ay = fy - iy;
    for (int j = 0; j < n; j++) for (int i = 0; i < n; i++) {
        int x = ix + i, y = iy + j;
        if (wrapu) { x %= t->w; if (x < 0) x += t->w; } else x = x < 0 ? 0 : x >= t->w ? t->w - 1 : x;
        if (wrapv) { y %= t->h; if (y < 0) y += t->h; } else y = y < 0 ? 0 : y >= t->h ? t->h - 1 : y;
        float wgt = lin ? (i ? ax : 1 - ax) * (j ? ay : 1 - ay) : 1.f;
        const uint8_t *p = t->pix + (y * t->w + x) * 4;
        acc[0] += p[2] * wgt; acc[1] += p[1] * wgt; acc[2] += p[0] * wgt; acc[3] += p[3] * wgt; tot += wgt;
    }
    for (int k = 0; k < 4; k++) o[k] = acc[k] / 255.f / (tot ? tot : 1);
}
static float bf(uint32_t f, const float *s, const float *d, int ch) {
    switch (f) {
    case 1: return 0; case 2: return 1; case 3: return s[ch]; case 4: return 1 - s[ch]; case 5: return s[3]; case 6: return 1 - s[3];
    case 7: return d[3]; case 8: return 1 - d[3]; case 9: return d[ch]; case 10: return 1 - d[ch]; default: return 1;
    }
}
static void put(int x, int y, const float *s) {
    uint8_t *p = tgt->pix + (y * tgt->w + x) * 4;
    float d[4] = { p[2] / 255.f, p[1] / 255.f, p[0] / 255.f, p[3] / 255.f }, o[4];
    if (rs[27]) {
        for (int ch = 0; ch < 4; ch++) {
            uint32_t sf = rs[19], df = rs[20], op = rs[171] ? rs[171] : 1;
            if (ch == 3 && rs[206]) { sf = rs[207]; df = rs[208]; op = rs[209] ? rs[209] : 1; }
            float a = s[ch] * bf(sf, s, d, ch), b = d[ch] * bf(df, s, d, ch);
            o[ch] = op == 2 ? a - b : op == 3 ? b - a : op == 4 ? fminf(s[ch], d[ch]) : op == 5 ? fmaxf(s[ch], d[ch]) : a + b;
        }
    } else memcpy(o, s, sizeof o);
    for (int k = 0; k < 4; k++) o[k] = o[k] < 0 ? 0 : o[k] > 1 ? 1 : o[k];
    p[2] = (uint8_t)(o[0] * 255 + .5f); p[1] = (uint8_t)(o[1] * 255 + .5f); p[0] = (uint8_t)(o[2] * 255 + .5f); p[3] = (uint8_t)(o[3] * 255 + .5f);
}
static void tri(const vtx_t *a, const vtx_t *b, const vtx_t *c) {
    float area = (b->x - a->x) * (c->y - a->y) - (b->y - a->y) * (c->x - a->x);
    if (fabsf(area) < 1e-8f) return;
    int x0 = (int)floorf(fminf(a->x, fminf(b->x, c->x))), x1 = (int)ceilf(fmaxf(a->x, fmaxf(b->x, c->x)));
    int y0 = (int)floorf(fminf(a->y, fminf(b->y, c->y))), y1 = (int)ceilf(fmaxf(a->y, fmaxf(b->y, c->y)));
    int cl = vpx, ct = vpy, cr = vpx + vpw, cb = vpy + vph;
    if (rs[174]) { cl = scl > cl ? scl : cl; ct = sct > ct ? sct : ct; cr = scr < cr ? scr : cr; cb = scb < cb ? scb : cb; }
    if (x0 < cl) x0 = cl; if (y0 < ct) y0 = ct; if (x1 > cr) x1 = cr; if (y1 > cb) y1 = cb;
    if (x1 > tgt->w) x1 = tgt->w; if (y1 > tgt->h) y1 = tgt->h;
    for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) {
        float px = x, py = y;   /* D3D9: centros de pixel en coordenadas enteras */
        float w0 = ((b->x - px) * (c->y - py) - (b->y - py) * (c->x - px)) / area;
        float w1 = ((c->x - px) * (a->y - py) - (c->y - py) * (a->x - px)) / area;
        float w2 = 1 - w0 - w1;
        if (w0 < 0 || w1 < 0 || w2 < 0) continue;
        float u = w0 * a->u + w1 * b->u + w2 * c->u, v = w0 * a->v + w1 * b->v + w2 * c->v, t[4], s[4];
        sample(tex[0], u, v, t);
        for (int k = 0; k < 4; k++) s[k] = t[k] * (w0 * a->c[k] + w1 * b->c[k] + w2 * c->c[k]);
        put(x, y, s);
    }
}
/* con ESA_HASH la huella es de todo lo que el juego manda dibujar (vertices, textura, viewport), sin pintar pixeles
   (con ESA_SHOT si se pinta) */
static uint64_t g_hd = 1469598103934665603ull; static int g_sin = -1; static unsigned g_nd;
static void mezcla(const void *p, size_t n) { const uint8_t *b = p; for (size_t i = 0; i < n; i++) g_hd = (g_hd ^ b[i]) * 1099511628211ull; }
void r_draw_base(uint32_t prim, uint32_t npr, const void *verts, uint32_t stride, const void *idx, int isz, uint32_t nv, int base) {
    (void)nv; decl_offsets();
    const uint8_t *vb = verts;
    int nidx = prim == 4 ? npr * 3 : npr + 2;
    vtx_t *v = malloc(sizeof(vtx_t) * (nidx + 1));
    for (int i = 0; i < nidx; i++) {
        int k = idx ? (isz == 2 ? ((const uint16_t *)idx)[i] : (int)((const uint32_t *)idx)[i]) + base : i;
        fetch(vb + (size_t)k * stride, &v[i]);
    }
    if (g_sin < 0) { const char *s = getenv("ESA_SHOT"); g_sin = getenv("ESA_HASH") ? (s && *s ? 1 : 2) : 0; }
    if (g_sin) {
        int e[7] = { prim, nidx, tex[0] ? tex[0]->w : 0, tex[0] ? tex[0]->h : 0, vpw, vph, (int)rs[27] };
        mezcla(e, sizeof e); mezcla(v, sizeof(vtx_t) * nidx); g_nd++;
        if (g_sin == 2) { free(v); return; }
    }
    if (prim == 4) for (int i = 0; i + 2 < nidx; i += 3) tri(&v[i], &v[i + 1], &v[i + 2]);
    else if (prim == 5) for (int i = 0; i + 2 < nidx; i++) tri(&v[i], &v[i + 1], &v[i + 2]);
    else if (prim == 6) for (int i = 1; i + 1 < nidx; i++) tri(&v[0], &v[i], &v[i + 1]);
    free(v);
}
void r_draw(uint32_t prim, uint32_t npr, const void *verts, uint32_t stride, const void *idx, int isz, uint32_t nv) {
    r_draw_base(prim, npr, verts, stride, idx, isz, nv, 0);
}

/* ---- PNG sin compresion (bloques "stored") */
static uint32_t crc_tab[256];
static uint32_t crc(uint32_t c, const uint8_t *p, size_t n) {
    if (!crc_tab[1]) for (uint32_t i = 0; i < 256; i++) { uint32_t k = i; for (int j = 0; j < 8; j++) k = k & 1 ? 0xedb88320 ^ (k >> 1) : k >> 1; crc_tab[i] = k; }
    c = ~c; while (n--) c = crc_tab[(c ^ *p++) & 255] ^ (c >> 8); return ~c;
}
static void be32(uint8_t *p, uint32_t v) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; }
static void chunk(FILE *f, const char *t, const uint8_t *d, uint32_t n) {
    uint8_t h[8]; be32(h, n); memcpy(h + 4, t, 4); fwrite(h, 1, 8, f); fwrite(d, 1, n, f);
    uint32_t c = crc(crc(0, (const uint8_t *)t, 4), d, n); be32(h, c); fwrite(h, 1, 4, f);
}
void r_save_png(rtex_t *t, const char *path) {
    FILE *f = fopen(path, "wb"); if (!f) return;
    fwrite("\x89PNG\r\n\x1a\n", 1, 8, f);
    uint8_t ih[13]; be32(ih, t->w); be32(ih + 4, t->h); ih[8] = 8; ih[9] = 2; ih[10] = ih[11] = ih[12] = 0; chunk(f, "IHDR", ih, 13);
    size_t row = t->w * 3 + 1, raw = row * t->h, nb = (raw + 65534) / 65535;
    uint8_t *z = malloc(raw + nb * 5 + 6), *r = malloc(raw);
    for (int y = 0; y < t->h; y++) { r[y * row] = 0; for (int x = 0; x < t->w; x++) { uint8_t *p = t->pix + (y * t->w + x) * 4; r[y * row + 1 + 3 * x] = p[2]; r[y * row + 2 + 3 * x] = p[1]; r[y * row + 3 + 3 * x] = p[0]; } }
    size_t o = 0; z[o++] = 0x78; z[o++] = 1; uint32_t a = 1, b = 0;
    for (size_t i = 0; i < raw; i += 65535) {
        size_t n = raw - i > 65535 ? 65535 : raw - i;
        z[o++] = i + n >= raw; z[o++] = n; z[o++] = n >> 8; z[o++] = ~n; z[o++] = (~n) >> 8;
        memcpy(z + o, r + i, n); o += n;
    }
    for (size_t i = 0; i < raw; i++) { a = (a + r[i]) % 65521; b = (b + a) % 65521; }
    be32(z + o, (b << 16) | a); o += 4;
    chunk(f, "IDAT", z, o); chunk(f, "IEND", NULL, 0); fclose(f); free(z); free(r);
}
void r_present(void) {
    frame++; g_frames = frame;
    { int esa_det_avanza(uint64_t us); esa_det_avanza(16667); }
    { /* ESA_HASH=N: huella FNV de la imagen cada N frames; ESA_FIN=N: salir en el frame N */
        static int cada = -1, fin; static uint64_t t0; struct timespec ts;
        if (cada < 0) { const char *h = getenv("ESA_HASH"), *f = getenv("ESA_FIN"); cada = h ? atoi(h) : 0; fin = f ? atoi(f) : 0; }
        if (cada && frame % cada == 0) {
            esa_log("[huella] %d %016llx (%u dibujos)\n", frame, (unsigned long long)g_hd, g_nd);
        }
        clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts); uint64_t t = ts.tv_sec * 1000000ull + ts.tv_nsec / 1000;
        if (fin && frame == fin / 2) t0 = t;
        if (fin && frame >= fin) { esa_log("[cpu] hilo principal, segunda mitad: %.3f ms por frame\n", (t - t0) / 1000.0 / (fin - fin / 2)); esa_exit(0); }
    }
    const char *s = getenv("ESA_SHOT"); int want = 0;
    if (g_shot_every && frame % g_shot_every == 0) want = 1;
    if (s) { char b[16]; snprintf(b, sizeof b, ",%d,", frame); char l[1024]; snprintf(l, sizeof l, ",%s,", s); if (strstr(l, b)) want = 1; }
    if (want) { char p[256]; snprintf(p, sizeof p, ESA_DATA "shot_%05d.png", frame); r_save_png(&bb, p); esa_log("[render] captura %s\n", p); }
}
int r_shader_id(void *s) { (void)s; return -1; }
