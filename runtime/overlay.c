/* Capa propia por encima del juego (fuera de su logica): aviso "Logro desbloqueado" (arriba al centro, ~4 s, con cola) y
 * lista de logros (L+R+SELECT abre/cierra; arriba/abajo recorre; Circulo cierra). Se dibuja en r_present, sobre la pantalla. */
#include <stdio.h>
#include <string.h>
#include <vitaGL.h>
#include <psp2/ctrl.h>
#include "esa.h"
#include "overlay_font.h"

int steam_local_total(void); int steam_local_logrado_i(int i); const char *steam_local_nombre_i(int i); int steam_local_cuenta(void);

#define PW 960.f
#define PH 544.f
static GLuint atlas; static int listo;
static char cola[8][48]; static int ncola, t_toast = -1; static char actual[48];
static int abierta, off, previo;

void overlay_toast(const char *id) { if (ncola < 8) { strncpy(cola[ncola], id, 47); cola[ncola][47] = 0; ncola++; } }
int overlay_abierto(void) { return abierta; }

static void init(void) {
    static uint8_t px[OF_W * OF_H * 4];
    for (int i = 0; i < OF_W * OF_H; i++) { px[4 * i] = px[4 * i + 1] = px[4 * i + 2] = 255; px[4 * i + 3] = of_alfa[i]; }
    glGenTextures(1, &atlas); glBindTexture(GL_TEXTURE_2D, atlas);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, OF_W, OF_H, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    listo = 1;
}
/* lote de rectangulos coloreados o con textura */
#define MQ 4096
static float qp[MQ * 12], qt[MQ * 12]; static uint8_t qc[MQ * 24]; static int nq;
static void quad(float x, float y, float w, float h, float u0, float v0, float u1, float v1, uint32_t c) {
    if (nq >= MQ) return;
    float xa = x / PW * 2 - 1, xb = (x + w) / PW * 2 - 1, ya = 1 - y / PH * 2, yb = 1 - (y + h) / PH * 2;
    float p[12] = { xa, ya, xb, ya, xa, yb, xb, ya, xb, yb, xa, yb }, t[12] = { u0, v0, u1, v0, u0, v1, u1, v0, u1, v1, u0, v1 };
    memcpy(qp + 12 * nq, p, sizeof p); memcpy(qt + 12 * nq, t, sizeof t);
    for (int i = 0; i < 6; i++) { uint8_t *q = qc + 24 * nq + 4 * i; q[0] = c; q[1] = c >> 8; q[2] = c >> 16; q[3] = c >> 24; }
    nq++;
}
static void vacia(int textura) {
    if (!nq) return;
    if (textura) { glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, atlas); } else glDisable(GL_TEXTURE_2D);
    glVertexPointer(2, GL_FLOAT, 0, qp); glTexCoordPointer(2, GL_FLOAT, 0, qt); glColorPointer(4, GL_UNSIGNED_BYTE, 0, qc);
    glDrawArrays(GL_TRIANGLES, 0, nq * 6); nq = 0;
}
#define RGBA(r, g, b, a) ((uint32_t)(r) | ((uint32_t)(g) << 8) | ((uint32_t)(b) << 16) | ((uint32_t)(a) << 24))
static void rect(float x, float y, float w, float h, uint32_t c) { quad(x, y, w, h, 0, 0, 0, 0, c); }
/* texto UTF-8 -> Latin-1; escala 1 = 12 px */
static int ancho(const char *s, float k) { float a = 0; for (const unsigned char *p = (const unsigned char *)s; *p; p++) { int c = *p; if (c == 0xC3 && p[1]) { c = p[1] + 64; p++; } else if (c == 0xC2 && p[1]) { c = p[1]; p++; } if (c >= 32) a += of_ancho[c - 32] * k; } return (int)a; }
static void texto(float x, float y, const char *s, float k, uint32_t c) {
    for (const unsigned char *p = (const unsigned char *)s; *p; p++) {
        int ch = *p; if (ch == 0xC3 && p[1]) { ch = p[1] + 64; p++; } else if (ch == 0xC2 && p[1]) { ch = p[1]; p++; }
        if (ch < 32 || ch > 255) continue;
        int i = ch - 32, cx = (i % OF_COLS) * OF_CW, cy = (i / OF_COLS) * OF_CH;
        quad(x, y, OF_CW * k, OF_CH * k, (float)cx / OF_W, (float)cy / OF_H, (float)(cx + OF_CW) / OF_W, (float)(cy + OF_CH) / OF_H, c);
        x += of_ancho[i] * k;
    }
}
static void trofeo(float x, float y, float s, uint32_t oro) {   /* copa dibujada con rectangulos */
    rect(x + 8 * s, y, 16 * s, 12 * s, oro); rect(x + 4 * s, y + 2 * s, 4 * s, 6 * s, oro); rect(x + 24 * s, y + 2 * s, 4 * s, 6 * s, oro);
    rect(x + 12 * s, y + 12 * s, 8 * s, 6 * s, oro); rect(x + 8 * s, y + 18 * s, 16 * s, 4 * s, oro); rect(x + 6 * s, y + 22 * s, 20 * s, 3 * s, RGBA(120, 90, 20, 255));
}
static void panel_toast(void) {
    if (t_toast < 0 && ncola) { memcpy(actual, cola[0], 48); memmove(cola[0], cola[1], 48 * 7); ncola--; t_toast = 0; }
    if (t_toast < 0) return;
    int a = t_toast < 20 ? t_toast * 255 / 20 : t_toast > 220 ? (240 - t_toast) * 255 / 20 : 255; if (a < 0) a = 0;
    char nom[64]; extern const char *steam_local_nombre_id(const char *); snprintf(nom, sizeof nom, "%s", steam_local_nombre_id(actual));
    float w = 360, x = (PW - w) / 2, y = 14;
    rect(x, y, w, 52, RGBA(10, 14, 28, a * 230 / 255)); rect(x, y, w, 2, RGBA(255, 200, 60, a)); rect(x, y + 50, w, 2, RGBA(255, 200, 60, a));
    trofeo(x + 10, y + 12, 1.0f, RGBA(255, 200, 60, a));
    texto(x + 52, y + 6, "¡Logro desbloqueado!", 1.0f, RGBA(255, 210, 90, a)); texto(x + 52, y + 26, nom, 1.25f, RGBA(255, 255, 255, a));
    vacia(1);
    if (++t_toast >= 240) t_toast = -1;
}
static void panel_lista(void) {
    int n = steam_local_total(), ok = steam_local_cuenta();
    rect(0, 0, PW, PH, RGBA(0, 0, 0, 170)); rect(180, 40, 600, 464, RGBA(10, 14, 28, 245)); rect(180, 40, 600, 2, RGBA(255, 200, 60, 255));
    char t[64]; snprintf(t, sizeof t, "Logros: %d de %d", ok, n); texto(200, 52, t, 1.6f, RGBA(255, 210, 90, 255));
    texto(200, 478, "Arriba/Abajo: recorrer   Círculo o L+R+SELECT: cerrar", 1.0f, RGBA(180, 190, 210, 255));
    int filas = 16; if (off > n - filas) off = n - filas; if (off < 0) off = 0;
    for (int i = 0; i < filas && off + i < n; i++) {
        int k = off + i, l = steam_local_logrado_i(k); float y = 92 + i * 24;
        rect(200, y, 560, 22, RGBA(l ? 40 : 20, l ? 60 : 24, l ? 40 : 34, 255));
        texto(210, y + 2, l ? "[X]" : "[  ]", 1.2f, l ? RGBA(120, 255, 120, 255) : RGBA(130, 130, 150, 255));
        texto(262, y + 2, steam_local_nombre_i(k), 1.2f, l ? RGBA(255, 255, 255, 255) : RGBA(150, 150, 170, 255));
    }
    vacia(1);
}
void overlay_draw(void) {
    SceCtrlData pad; sceCtrlPeekBufferPositive(0, &pad, 1);
    unsigned b = pad.buttons, comb = SCE_CTRL_LTRIGGER | SCE_CTRL_RTRIGGER | SCE_CTRL_SELECT;
    static unsigned antes; int pulsa = b & ~antes; antes = b;
    if ((b & comb) == comb && !(previo)) { abierta = !abierta; off = 0; previo = 1; } else if ((b & comb) != comb) previo = 0;
    if (abierta) { if (pulsa & SCE_CTRL_CIRCLE) abierta = 0; if (pulsa & SCE_CTRL_DOWN) off++; if (pulsa & SCE_CTRL_UP) off--; }
    if (!abierta && t_toast < 0 && !ncola) return;
    if (!listo) init();
    GLboolean sc = glIsEnabled(GL_SCISSOR_TEST); glDisable(GL_SCISSOR_TEST);
    glBindFramebuffer(GL_FRAMEBUFFER, 0); glViewport(0, 0, 960, 544);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    if (abierta) panel_lista(); else panel_toast();
    if (sc) glEnable(GL_SCISSOR_TEST);
}
