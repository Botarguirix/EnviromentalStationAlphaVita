/* Direct3D 9 falso para Chowdren. Los objetos COM viven en memoria del juego: [0] = puntero a la vtable
 * (direcciones falsas o thunks que x64_dispatch convierte en estas funciones). El dibujo real lo hace render.c
 * (vitaGL en la Vita, rasterizador por software en el PC). Metodos sin implementar: registran el hueco y devuelven S_OK. */
#include <sys/stat.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "esa.h"
#include "render.h"

#define M(name) static uint64_t name(uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, uint32_t sp)
#define THIS ((uint32_t)rcx)
static int g_trace_d3d;
int d3d_trazando(void) { return g_trace_d3d; }

/* ------------------------------------------------------------ objetos */
typedef struct obj { uint32_t guest; int kind; int refs; void *nat; } obj_t;
enum { K_D3D, K_DEV, K_TEX, K_SURF, K_VB, K_IB, K_VS, K_PS, K_DECL, K_QUERY, K_SWAP };
static uint64_t make_obj(uint64_t vtbl, int kind, void *nat) {
    uint32_t g = (uint32_t)(uintptr_t)calloc(1, 64);
    S64(g, vtbl); S64(g + 8, (uint32_t)(uintptr_t)nat); S32(g + 16, kind); S32(g + 20, 1);
    return g;
}
static void *nat_of(uint64_t g) { return g ? PTR(L64((uint32_t)g + 8)) : NULL; }

/* huecos sin implementar: una funcion por hueco que dice cual es */
#define STUB(iface, i) static uint64_t st_##iface##_##i(uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, uint32_t sp) { \
    UNUSED; static int once; if (!once++) esa_log("[d3d9] " #iface " metodo %d sin implementar (rdx=0x%llx r8=0x%llx)\n", i, (unsigned long long)rdx, (unsigned long long)r8); return 0; }
#define S10(f, b) STUB(f, b##0) STUB(f, b##1) STUB(f, b##2) STUB(f, b##3) STUB(f, b##4) STUB(f, b##5) STUB(f, b##6) STUB(f, b##7) STUB(f, b##8) STUB(f, b##9)
STUB(dev, 0) STUB(dev, 1) STUB(dev, 2) STUB(dev, 3) STUB(dev, 4) STUB(dev, 5) STUB(dev, 6) STUB(dev, 7) STUB(dev, 8) STUB(dev, 9)
S10(dev, 1) S10(dev, 2) S10(dev, 3) S10(dev, 4) S10(dev, 5) S10(dev, 6) S10(dev, 7) S10(dev, 8) S10(dev, 9) S10(dev, 10)
STUB(dev, 110) STUB(dev, 111) STUB(dev, 112) STUB(dev, 113) STUB(dev, 114) STUB(dev, 115) STUB(dev, 116) STUB(dev, 117) STUB(dev, 118)
#define P10(f, b) st_##f##_##b##0, st_##f##_##b##1, st_##f##_##b##2, st_##f##_##b##3, st_##f##_##b##4, st_##f##_##b##5, st_##f##_##b##6, st_##f##_##b##7, st_##f##_##b##8, st_##f##_##b##9
static fn_t DEV[119] = { st_dev_0, st_dev_1, st_dev_2, st_dev_3, st_dev_4, st_dev_5, st_dev_6, st_dev_7, st_dev_8, st_dev_9,
    P10(dev, 1), P10(dev, 2), P10(dev, 3), P10(dev, 4), P10(dev, 5), P10(dev, 6), P10(dev, 7), P10(dev, 8), P10(dev, 9), P10(dev, 10),
    st_dev_110, st_dev_111, st_dev_112, st_dev_113, st_dev_114, st_dev_115, st_dev_116, st_dev_117, st_dev_118 };
STUB(res, 0) STUB(res, 1) STUB(res, 2) STUB(res, 3) STUB(res, 4) STUB(res, 5) STUB(res, 6) STUB(res, 7) STUB(res, 8) STUB(res, 9)
S10(res, 1) STUB(res, 20) STUB(res, 21)

/* IUnknown comun */
M(u_qi) { UNUSED; if (r8) S64((uint32_t)r8, rcx); return 0; }
M(u_addref) { UNUSED; uint32_t r = L32(THIS + 20) + 1; S32(THIS + 20, r); return r; }
M(u_release) {
    UNUSED; uint32_t r = L32(THIS + 20); if (r) r--; S32(THIS + 20, r);
    if (!r) {
        int k = L32(THIS + 16);
        if (k == K_TEX || k == K_SURF) r_tex_release(nat_of(rcx));
        else if (k == K_VB || k == K_IB) free(nat_of(rcx));
    }
    return r;
}

/* ------------------------------------------------------------ IDirect3D9 */
static uint64_t g_vt_d3d, g_vt_dev, g_vt_tex, g_vt_surf, g_vt_vb, g_vt_ib, g_vt_simple, g_vt_query;
static uint64_t g_dev, g_d3d;
M(d_count) { UNUSED; return 1; }
M(d_ident) {
    UNUSED; uint32_t p = (uint32_t)r9; memset(PTR(p), 0, 1100);
    strcpy((char *)PTR(p), "vitagl"); strcpy((char *)PTR(p + 512), "PS Vita SGX543MP4+"); return 0;
}
M(d_modecount) { UNUSED; return 1; }
static void fill_mode(uint32_t m) { S32(m, PLAT_W_R); S32(m + 4, PLAT_H_R); S32(m + 8, 60); S32(m + 12, 22 /* X8R8G8B8 */); }
M(d_enummode) { UNUSED; fill_mode((uint32_t)ARG(5)); return 0; }
M(d_dispmode) { UNUSED; fill_mode((uint32_t)rdx == 0 ? (uint32_t)r8 : (uint32_t)r8); return 0; }
M(d_ok) { UNUSED; return 0; }
static void fill_caps(uint32_t c) {
    memset(PTR(c), 0xff, 304);
    S32(c, 1); S32(c + 4, 0);
    S32(c + 88, 4096); S32(c + 92, 4096); S32(c + 96, 0); S32(c + 100, 8192); S32(c + 104, 4096); S32(c + 108, 1);
    float f = 1e10f; memcpy(PTR(c + 112), &f, 4);
    float gb = -1e8f; memcpy(PTR(c + 116), &gb, 4); memcpy(PTR(c + 120), &gb, 4); gb = 1e8f; memcpy(PTR(c + 124), &gb, 4); memcpy(PTR(c + 128), &gb, 4);
    S32(c + 132, 0); S32(c + 148, 8); S32(c + 152, 8); S32(c + 160, 0); S32(c + 164, 0); S32(c + 168, 0); S32(c + 172, 0);
    f = 64.f; memcpy(PTR(c + 176), &f, 4); S32(c + 180, 0xfffff); S32(c + 184, 0xffffff); S32(c + 188, 16); S32(c + 192, 255);
    S32(c + 196, 0xFFFE0300); S32(c + 200, 256); S32(c + 204, 0xFFFF0300); f = 65504.f; memcpy(PTR(c + 208), &f, 4);
    S32(c + 220, 0); S32(c + 224, 0); S32(c + 228, 0); S32(c + 232, 1); S32(c + 240, 1);
    S32(c + 288, 65535); S32(c + 292, 65535); S32(c + 296, 32768); S32(c + 300, 32768);
}
M(d_caps) { UNUSED; fill_caps((uint32_t)r9); return 0; }
M(d_monitor) { UNUSED; return 0x1234; }
M(d_createdevice) {
    UNUSED; uint32_t pp = (uint32_t)ARG(6), out = (uint32_t)ARG(7);
    uint32_t bw = L32(pp), bh = L32(pp + 4), fmt = L32(pp + 8), win = L32(pp + 36);
    esa_log("[d3d9] CreateDevice: backbuffer %ux%u formato %u ventana %u flags 0x%x\n", bw, bh, fmt, win, (unsigned)r9);
    r_init(bw, bh);
    g_dev = make_obj(g_vt_dev, K_DEV, NULL);
    S64(out, g_dev); return 0;
}
static fn_t D3D[17] = { u_qi, u_addref, u_release, d_ok, d_count, d_ident, d_modecount, d_enummode, d_dispmode,
                        d_ok, d_ok, d_ok, d_ok, d_ok, d_caps, d_monitor, d_createdevice };

uint64_t nat_Direct3DCreate9(uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, uint32_t sp) {
    UNUSED; g_trace_d3d = getenv("ESA_D3DLOG") != NULL;
    esa_log("[d3d9] Direct3DCreate9(%u)\n", (unsigned)rcx);
    if (!g_vt_d3d) {
        g_vt_d3d = esa_make_vtbl(D3D, 17);
    }
    extern void d3d9_build_vtables(void);
    d3d9_build_vtables();
    g_d3d = make_obj(g_vt_d3d, K_D3D, NULL);
    return g_d3d;
}

/* ------------------------------------------------------------ dispositivo */
#define DT(fmt, ...) do { if (g_trace_d3d) esa_log("[d3d] " fmt "\n", ##__VA_ARGS__); } while (0)
M(dv_testcoop) { UNUSED; return 0; }
M(dv_texmem) { UNUSED; return 96u << 20; }
M(dv_getd3d) { UNUSED; S64((uint32_t)rdx, g_d3d); return 0; }
M(dv_caps) { UNUSED; fill_caps((uint32_t)rdx); return 0; }
M(dv_dispmode) { UNUSED; fill_mode((uint32_t)r8); return 0; }
M(dv_reset) { UNUSED; uint32_t pp = (uint32_t)rdx; esa_log("[d3d9] Reset %ux%u\n", L32(pp), L32(pp + 4)); r_init(L32(pp), L32(pp + 4)); return 0; }
/* traza de un frame (ux0:data/esa/trazad3d*.txt): a los 5000 frames (ya en la sala) registra todas las llamadas de un frame y vuelca el
   código de los sombreadores de píxeles a ux0:data/esa/sombreadores/ps_NN.bin */
#include <dirent.h>
static int traza_on = -1, traza_frame;
static int hay_traza(void) {
    DIR *d = opendir(ESA_DATA); if (!d) return 0; struct dirent *e; int r = 0;
    while ((e = readdir(d))) if (!strncmp(e->d_name, "trazad3d", 8)) r = 1;
    closedir(d); return r;
}
M(dv_present) {
    UNUSED; DT("Present");
    if (traza_on < 0) traza_on = hay_traza();
    if (traza_on) {
        traza_frame++;
        /* también un frame tras 2 s fuera del frame de partida (GAME OVER, menú): el gancho de trucos deja de contar */
        extern volatile unsigned g_frames_juego; static unsigned ult, quietos, fuera_hecho;
        if (g_frames_juego && g_frames_juego == ult) quietos++; else quietos = 0; ult = g_frames_juego;
        if (g_trace_d3d) g_trace_d3d = 0;
        else if (traza_frame == 5000 || (quietos == 120 && fuera_hecho++ < 2)) { g_trace_d3d = 1; esa_log("[d3d] --- traza de un frame (%s) ---\n", quietos >= 120 ? "fuera de la partida" : "frame 5000"); }
    }
    r_present(); return 0;
}
static uint64_t g_backbuf;
M(dv_getbackbuffer) {
    UNUSED; if (!g_backbuf) g_backbuf = make_obj(g_vt_surf, K_SURF, r_backbuffer());
    u_addref(g_backbuf, 0, 0, 0, 0); S64((uint32_t)ARG(5), g_backbuf); return 0;
}
M(dv_createtexture) {
    UNUSED; uint32_t w = (uint32_t)rdx, h = (uint32_t)r8, lv = (uint32_t)r9, usage = (uint32_t)ARG(5), fmt = (uint32_t)ARG(6), pool = (uint32_t)ARG(7);
    uint32_t out = (uint32_t)ARG(8);
    DT("CreateTexture %ux%u niveles %u uso 0x%x formato %u pool %u", w, h, lv, usage, fmt, pool);
    rtex_t *t = r_tex_create(w, h, fmt, (usage & 1) != 0);
    if (!t) return 0x8876017C; /* D3DERR_OUTOFVIDEOMEMORY */
    S64(out, make_obj(g_vt_tex, K_TEX, t)); return 0;
}
M(dv_createvb) {
    UNUSED; uint32_t len = (uint32_t)rdx, out = (uint32_t)ARG(6);
    DT("CreateVertexBuffer %u bytes uso 0x%x fvf 0x%x", len, (unsigned)r8, (unsigned)r9);
    uint32_t *b = calloc(1, len + 16); b[0] = len;
    S64(out, make_obj(g_vt_vb, K_VB, b)); return 0;
}
M(dv_createib) {
    UNUSED; uint32_t len = (uint32_t)rdx, out = (uint32_t)ARG(6);
    DT("CreateIndexBuffer %u bytes formato %u", len, (unsigned)r9);
    uint32_t *b = calloc(1, len + 16); b[0] = len; b[1] = (uint32_t)r9;
    S64(out, make_obj(g_vt_ib, K_IB, b)); return 0;
}
M(dv_creatert) {
    UNUSED; uint32_t w = (uint32_t)rdx, h = (uint32_t)r8, fmt = (uint32_t)r9, out = (uint32_t)ARG(8);
    DT("CreateRenderTarget %ux%u formato %u", w, h, fmt);
    S64(out, make_obj(g_vt_surf, K_SURF, r_tex_create(w, h, fmt, 1))); return 0;
}
M(dv_createds) { UNUSED; uint32_t out = (uint32_t)ARG(8); S64(out, make_obj(g_vt_surf, K_SURF, NULL)); return 0; }
M(dv_stretchrect) {
    UNUSED; DT("StretchRect");
    r_stretch(nat_of(rdx), (int *)(r8 ? PTR(r8) : NULL), nat_of(r9), (int *)(ARG(5) ? PTR(ARG(5)) : NULL), (int)ARG(6));
    return 0;
}
M(dv_colorfill) { UNUSED; r_colorfill(nat_of(rdx), r8 ? (int *)PTR(r8) : NULL, (uint32_t)r9); return 0; }
M(dv_setrt) { UNUSED; DT("SetRenderTarget %u", (unsigned)rdx); if (rdx == 0) r_set_target(nat_of(r8)); return 0; }
M(dv_getrt) {
    UNUSED; if (!g_backbuf) g_backbuf = make_obj(g_vt_surf, K_SURF, r_backbuffer());
    u_addref(g_backbuf, 0, 0, 0, 0); S64((uint32_t)r8, g_backbuf); return 0;
}
M(dv_begin) { UNUSED; return 0; }
M(dv_end) { UNUSED; return 0; }
M(dv_clear) {
    UNUSED; uint32_t flags = (uint32_t)r9, color = (uint32_t)ARG(5);
    DT("Clear flags %u color %08x", flags, color);
    if (flags & 1) r_clear(color);
    return 0;
}
M(dv_settransform) {
    UNUSED; const float *m = PTR(r8);
    DT("SetTransform %u: [%.3f %.3f %.3f %.3f | %.3f %.3f %.3f %.3f | %.3f %.3f %.3f %.3f | %.3f %.3f %.3f %.3f]", (unsigned)rdx,
       m[0], m[1], m[2], m[3], m[4], m[5], m[6], m[7], m[8], m[9], m[10], m[11], m[12], m[13], m[14], m[15]);
    r_set_transform((uint32_t)rdx, m); return 0;
}
M(dv_setviewport) { UNUSED; uint32_t v = (uint32_t)rdx; r_set_viewport(L32(v), L32(v + 4), L32(v + 8), L32(v + 12)); return 0; }
M(dv_setrs) { UNUSED; r_set_render_state((uint32_t)rdx, (uint32_t)r8); return 0; }
M(dv_settexture) { UNUSED; r_set_texture((uint32_t)rdx, nat_of(r8)); return 0; }
M(dv_settss) { UNUSED; r_set_tss((uint32_t)rdx, (uint32_t)r8, (uint32_t)r9); return 0; }
M(dv_setss) { UNUSED; r_set_sampler((uint32_t)rdx, (uint32_t)r8, (uint32_t)r9); return 0; }
M(dv_setscissor) { UNUSED; uint32_t p = (uint32_t)rdx; r_set_scissor(L32(p), L32(p + 4), L32(p + 8), L32(p + 12)); return 0; }
M(dv_drawprimup) {
    UNUSED; if (g_trace_d3d) { const float *q = PTR(r9); DT("DrawPrimitiveUP tipo %u n %u stride %u; vertice 0: %.1f %.1f %.3f %.3f | %.1f %.1f %.3f %.3f", (unsigned)rdx, (unsigned)r8, (unsigned)ARG(5), q[0], q[1], q[2], q[3], q[4], q[5], q[6], q[7]); }
    r_draw((uint32_t)rdx, (uint32_t)r8, PTR(r9), (uint32_t)ARG(5), NULL, 0, 0);
    return 0;
}
M(dv_drawidxprimup) {
    UNUSED; uint32_t prim = (uint32_t)rdx, minv = (uint32_t)r8, nv = (uint32_t)r9, npr = (uint32_t)ARG(5);
    uint32_t idx = (uint32_t)ARG(6), ifmt = (uint32_t)ARG(7), vd = (uint32_t)ARG(8), stride = (uint32_t)ARG(9);
    DT("DrawIndexedPrimitiveUP tipo %u nprim %u nv %u fmt %u stride %u", prim, npr, nv, ifmt, stride);
    (void)minv; r_draw(prim, npr, PTR(vd), stride, PTR(idx), ifmt == 101 ? 2 : 4, nv);
    return 0;
}
static uint32_t *g_vb; static uint32_t g_vb_off, g_vb_stride; static uint32_t *g_ib;
M(dv_drawprim) {
    UNUSED; DT("DrawPrimitive tipo %u inicio %u n %u", (unsigned)rdx, (unsigned)r8, (unsigned)r9);
    if (g_vb) r_draw((uint32_t)rdx, (uint32_t)r9, (uint8_t *)(g_vb + 4) + g_vb_off + (uint32_t)r8 * g_vb_stride, g_vb_stride, NULL, 0, 0);
    return 0;
}
M(dv_drawidxprim) {
    UNUSED; int32_t base = (int32_t)rdx; uint32_t nv = (uint32_t)ARG(5), start = (uint32_t)ARG(6), npr = (uint32_t)ARG(7);
    DT("DrawIndexedPrimitive tipo %u base %d nv %u inicio %u nprim %u", (unsigned)rdx, base, nv, start, npr);
    if (g_vb && g_ib) {
        int isz = g_ib[1] == 101 ? 2 : 4;
        r_draw_base((uint32_t)rdx, npr, (uint8_t *)(g_vb + 4) + g_vb_off, g_vb_stride, (uint8_t *)(g_ib + 4) + start * isz, isz, nv, base);
    }
    return 0;
}
M(dv_createdecl) {
    UNUSED; uint32_t e = (uint32_t)rdx; int n = 0;
    while (L16(e + 8 * n) != 0xff && n < 32) n++;
    uint8_t *d = malloc(8 * (n + 1)); memcpy(d, PTR(e), 8 * (n + 1));
    S64((uint32_t)r8, make_obj(g_vt_simple, K_DECL, d)); return 0;
}
M(dv_setdecl) { UNUSED; r_set_decl(nat_of(rdx)); return 0; }
M(dv_setfvf) { UNUSED; r_set_fvf((uint32_t)rdx); return 0; }
static uint32_t shader_len(uint32_t p) { uint32_t n = 0; while (L32(p + 4 * n) != 0x0000FFFF && n < 65536) n++; return 4 * (n + 1); }
M(dv_createvs) {
    UNUSED; uint32_t len = shader_len((uint32_t)rdx);
    S64((uint32_t)r8, make_obj(g_vt_simple, K_VS, r_shader_create(0, PTR(rdx), len))); return 0;
}
extern int r_shader_id(void *s);
M(dv_createps) {
    UNUSED; uint32_t len = shader_len((uint32_t)rdx);
    void *s = r_shader_create(1, PTR(rdx), len);
    if (traza_on < 0) traza_on = hay_traza();
    if (traza_on) {
        char p[128]; mkdir(ESA_DATA "sombreadores", 0777);
        snprintf(p, sizeof p, ESA_DATA "sombreadores/ps_%02d.bin", r_shader_id(s));
        FILE *f = fopen(p, "wb"); if (f) { fwrite(PTR(rdx), 1, len, f); fclose(f); }
        esa_log("[d3d] CreatePixelShader %d: %u bytes\n", r_shader_id(s), len);
    }
    S64((uint32_t)r8, make_obj(g_vt_simple, K_PS, s)); return 0;
}
M(dv_setvs) { UNUSED; r_set_shader(0, nat_of(rdx)); return 0; }
M(dv_setps) { UNUSED; DT("SetPixelShader %d", r_shader_id(nat_of(rdx))); r_set_shader(1, nat_of(rdx)); return 0; }
M(dv_setvsc) { UNUSED; r_set_consts(0, (uint32_t)rdx, (const float *)PTR(r8), (uint32_t)r9); return 0; }
M(dv_setpsc) { UNUSED; if (g_trace_d3d) { const float *c = PTR(r8); DT("SetPixelShaderConstantF %u n %u: %.3f %.3f %.3f %.3f", (unsigned)rdx, (unsigned)r9, c[0], c[1], c[2], c[3]); } r_set_consts(1, (uint32_t)rdx, (const float *)PTR(r8), (uint32_t)r9); return 0; }
M(dv_setstream) {
    UNUSED; if (rdx == 0) { g_vb = nat_of(r8); g_vb_off = (uint32_t)r9; g_vb_stride = (uint32_t)ARG(5); }
    return 0;
}
M(dv_setindices) { UNUSED; g_ib = nat_of(rdx); return 0; }
M(dv_createquery) { UNUSED; if (r8) S64((uint32_t)r8, make_obj(g_vt_query, K_QUERY, NULL)); return 0; }
M(dv_getrs) { UNUSED; S32((uint32_t)r8, 0); return 0; }
M(dv_getscissor) { UNUSED; return 0; }

/* ------------------------------------------------------------ textura y superficie */
M(t_leveldesc) {
    UNUSED; rtex_t *t = nat_of(rcx); uint32_t d = (uint32_t)r8;
    S32(d, t ? t->fmt : 21); S32(d + 4, 3); S32(d + 8, t && t->rt ? 1 : 0); S32(d + 12, 0); S32(d + 16, 0); S32(d + 20, 0);
    S32(d + 24, t ? t->w : 0); S32(d + 28, t ? t->h : 0); return 0;
}
M(t_levelcount) { UNUSED; return 1; }
M(t_surface) {
    UNUSED; rtex_t *t = nat_of(rcx);
    S64((uint32_t)r8, make_obj(g_vt_surf, K_SURF, t)); if (t) t->refs++; return 0;
}
M(t_lock) {
    UNUSED; rtex_t *t = nat_of(rcx); uint32_t lr = (uint32_t)r8;
    if (!t) return 0x8876086C;
    uint8_t *p = r_tex_lock(t);
    uint32_t pitch = t->w * t->bpp;
    uint32_t off = 0;
    if (r9) off = L32((uint32_t)r9 + 4) * pitch + L32((uint32_t)r9) * t->bpp;
    S32(lr, pitch); S64(lr + 8, (uint32_t)(uintptr_t)(p + off));
    return 0;
}
M(t_unlock) {
    UNUSED; rtex_t *t = nat_of(rcx);
    if (t && t->pix && t->w == 74 && t->h == 17 && getenv("ESA_VOL")) {   /* PC: volcado BGRA para comparar original y traducido */
        FILE *vf = fopen(getenv("ESA_VOL"), "wb"); if (vf) { fwrite(t->pix, 4, 74 * 17, vf); fclose(vf); }
    }
    if (t) r_tex_unlock(t); return 0;
}
M(s_desc) { return t_leveldesc(rcx, 0, rdx, 0, sp); }
M(s_lock) { return t_lock(rcx, 0, rdx, r8, sp); }
M(s_unlock) { return t_unlock(rcx, 0, 0, 0, sp); }
M(s_container) { UNUSED; return 0x80004002; }
/* buffers de vertices e indices */
M(b_lock) {
    UNUSED; uint32_t *b = nat_of(rcx); uint32_t off = (uint32_t)rdx;
    S64((uint32_t)r9, (uint32_t)(uintptr_t)((uint8_t *)(b + 4) + off)); return 0;
}
M(b_unlock) { UNUSED; return 0; }
M(b_desc) { UNUSED; uint32_t *b = nat_of(rcx); uint32_t d = (uint32_t)rdx; memset(PTR(d), 0, 24); S32(d + 16, b[0]); return 0; }
M(q_issue) { UNUSED; return 0; }
M(q_getdata) { UNUSED; if (rdx && r8) memset(PTR(rdx), 0xff, (size_t)r8 > 8 ? 8 : (size_t)r8); return 0; }

void d3d9_build_vtables(void) {
    if (g_vt_dev) return;
    fn_t v[119]; memcpy(v, DEV, sizeof v);
    v[0] = u_qi; v[1] = u_addref; v[2] = u_release; v[3] = dv_testcoop; v[4] = dv_texmem; v[6] = dv_getd3d; v[7] = dv_caps; v[8] = dv_dispmode;
    v[16] = dv_reset; v[17] = dv_present; v[18] = dv_getbackbuffer; v[23] = dv_createtexture; v[26] = dv_createvb; v[27] = dv_createib;
    v[28] = dv_creatert; v[29] = dv_createds; v[34] = dv_stretchrect; v[35] = dv_colorfill; v[37] = dv_setrt; v[38] = dv_getrt;
    v[41] = dv_begin; v[42] = dv_end; v[43] = dv_clear; v[44] = dv_settransform; v[47] = dv_setviewport; v[57] = dv_setrs; v[58] = dv_getrs;
    v[65] = dv_settexture; v[67] = dv_settss; v[69] = dv_setss; v[75] = dv_setscissor; v[76] = dv_getscissor;
    v[81] = dv_drawprim; v[82] = dv_drawidxprim; v[83] = dv_drawprimup; v[84] = dv_drawidxprimup;
    v[86] = dv_createdecl; v[87] = dv_setdecl; v[89] = dv_setfvf; v[91] = dv_createvs; v[92] = dv_setvs; v[94] = dv_setvsc;
    v[100] = dv_setstream; v[104] = dv_setindices; v[106] = dv_createps; v[107] = dv_setps; v[109] = dv_setpsc; v[118] = dv_createquery;
    g_vt_dev = esa_make_vtbl(v, 119);
    fn_t r[22] = { st_res_0, st_res_1, st_res_2, st_res_3, st_res_4, st_res_5, st_res_6, st_res_7, st_res_8, st_res_9, P10(res, 1), st_res_20, st_res_21 };
    r[0] = u_qi; r[1] = u_addref; r[2] = u_release;
    fn_t t[22]; memcpy(t, r, sizeof t); t[13] = t_levelcount; t[17] = t_leveldesc; t[18] = t_surface; t[19] = t_lock; t[20] = t_unlock;
    g_vt_tex = esa_make_vtbl(t, 22);
    fn_t s[22]; memcpy(s, r, sizeof s); s[11] = s_container; s[12] = s_desc; s[13] = s_lock; s[14] = s_unlock;
    g_vt_surf = esa_make_vtbl(s, 17);
    fn_t b[22]; memcpy(b, r, sizeof b); b[11] = b_lock; b[12] = b_unlock; b[13] = b_desc;
    g_vt_vb = esa_make_vtbl(b, 14); g_vt_ib = esa_make_vtbl(b, 14);
    g_vt_simple = esa_make_vtbl(r, 6);
    fn_t q[22]; memcpy(q, r, sizeof q); q[6] = q_issue; q[7] = q_getdata;
    g_vt_query = esa_make_vtbl(q, 8);
}
