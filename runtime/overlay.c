/* Capa propia por encima del juego (fuera de su logica), como pide VitaComun (guias/LOGROS_LOCALES.md §5-6, conocimiento/10):
 *  - aviso "¡Logro desbloqueado!" arriba al centro, ~4 s, con fundido y cola;
 *  - MENÚ DEL PORT con SELECT (el juego no usa SELECT): "Logros: N de M" -> lista ([X] conseguido / [ ] pendiente).
 *    Mientras está abierto el juego queda CONGELADO (se muestra la última imagen; la partida ni avanza ni recibe botones).
 *    Arriba/abajo recorren, Cruz entra, Círculo o SELECT vuelven. Al salir se espera a soltar los botones.
 * Fuente: Pixelify Sans (SIL OFL 1.1), atlas en overlay_font.h. */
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
static int abierta, off, previo;   /* abierta: 0 cerrado, 1 menú del port, 2 lista de logros */
static int sel, pedido;

void overlay_toast(const char *id) { if (ncola < 8) { strncpy(cola[ncola], id, 47); cola[ncola][47] = 0; ncola++; } }
int overlay_abierto(void) { return abierta; }

static void init(void) {
    static uint8_t px[OF_W * OF_H * 4];
    for (int i = 0; i < OF_W * OF_H; i++) { px[4 * i] = px[4 * i + 1] = px[4 * i + 2] = 255; px[4 * i + 3] = of_alfa[i]; }
    px[3] = 255;   /* texel (0,0), en la celda del espacio: opaco, para los rectángulos (antes salían transparentes) */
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
static void rect(float x, float y, float w, float h, uint32_t c) { float u = 0.5f / OF_W, v = 0.5f / OF_H; quad(x, y, w, h, u, v, u, v, c); }
/* texto UTF-8 -> Latin-1; escala 1 = 12 px */
static int ancho(const char *s, float k) { float a = 0; for (const unsigned char *p = (const unsigned char *)s; *p; p++) { int c = *p; if (c == 0xC3 && p[1]) { c = p[1] + 64; p++; } else if (c == 0xC2 && p[1]) { c = p[1]; p++; } if (c >= 32) a += of_ancho[c - 32] * k; } return (int)a; }
static void texto(float x, float y, const char *s, float k, uint32_t c) {
    for (const unsigned char *p = (const unsigned char *)s; *p; p++) {
        int ch = *p; if (ch == 0xC3 && p[1]) { ch = p[1] + 64; p++; } else if (ch == 0xC2 && p[1]) { ch = p[1]; p++; }
        if (ch < 32 || ch > 255) continue;
        if (ch == 32) { x += of_ancho[0] * k; continue; }   /* el espacio no se dibuja (su celda tiene el texel opaco) */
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
    texto(x + 52, y + 4, "¡Logro desbloqueado!", 0.9f, RGBA(255, 210, 90, a)); texto(x + 52, y + 24, nom, 1.1f, RGBA(255, 255, 255, a));
    vacia(1);
    if (++t_toast >= 240) t_toast = -1;
}
static void panel_lista(void) {
    int n = steam_local_total(), ok = steam_local_cuenta();
    rect(0, 0, PW, PH, RGBA(0, 0, 0, 170)); rect(180, 40, 600, 464, RGBA(10, 14, 28, 245)); rect(180, 40, 600, 2, RGBA(255, 200, 60, 255));
    char t[64]; snprintf(t, sizeof t, "Logros: %d de %d", ok, n); texto(200, 50, t, 1.3f, RGBA(255, 210, 90, 255));
    texto(200, 474, "Arriba/Abajo: recorrer    Círculo: volver    SELECT: al juego", 0.9f, RGBA(180, 190, 210, 255));
    int filas = 16; if (off > n - filas) off = n - filas; if (off < 0) off = 0;
    for (int i = 0; i < filas && off + i < n; i++) {
        int k = off + i, l = steam_local_logrado_i(k); float y = 92 + i * 24;
        rect(200, y, 560, 22, RGBA(l ? 40 : 20, l ? 60 : 24, l ? 40 : 34, 255));
        texto(210, y + 1, l ? "[X]" : "[  ]", 1.0f, l ? RGBA(120, 255, 120, 255) : RGBA(130, 130, 150, 255));
        texto(256, y + 1, steam_local_nombre_i(k), 1.0f, l ? RGBA(255, 255, 255, 255) : RGBA(150, 150, 170, 255));
    }
    vacia(1);
}
static void panel_menu(void) {
    int n = steam_local_total(), ok = steam_local_cuenta();
    rect(0, 0, PW, PH, RGBA(0, 0, 0, 150)); rect(250, 150, 460, 230, RGBA(10, 14, 28, 245));
    rect(250, 150, 460, 2, RGBA(255, 200, 60, 255)); rect(250, 378, 460, 2, RGBA(255, 200, 60, 255));
    texto(272, 162, "Menú del port", 1.3f, RGBA(255, 210, 90, 255));
    char l0[64]; snprintf(l0, sizeof l0, "Logros: %d de %d", ok, n);
    const char *op[2] = { l0, "Volver al juego" };
    for (int i = 0; i < 2; i++) {
        float y = 214 + i * 40;
        if (sel == i) rect(266, y - 4, 428, 30, RGBA(60, 70, 110, 255));
        if (i == 0) trofeo(276, y - 1, 0.8f, RGBA(255, 200, 60, 255));
        texto(310, y, op[i], 1.1f, sel == i ? RGBA(255, 255, 255, 255) : RGBA(170, 175, 195, 255));
    }
    texto(272, 350, "Cruz: elegir    Círculo o SELECT: volver al juego", 0.9f, RGBA(180, 190, 210, 255));
    vacia(1);
}
/* aviso de logro: cada frame; y detecta SELECT para pedir el menú (lo abre overlay_menu_si_pedido, en r_present) */
void overlay_draw(void) {
    SceCtrlData pad; sceCtrlPeekBufferPositive(0, &pad, 1);
    unsigned b = pad.buttons; static unsigned antes; unsigned pulsa = b & ~antes; antes = b;
    if (pulsa & SCE_CTRL_SELECT) pedido = 1;
    if (t_toast < 0 && !ncola) return;
    if (!listo) init();
    GLboolean sc = glIsEnabled(GL_SCISSOR_TEST); glDisable(GL_SCISSOR_TEST);
    glBindFramebuffer(GL_FRAMEBUFFER, 0); glViewport(0, 0, 960, 544);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    panel_toast();
    if (sc) glEnable(GL_SCISSOR_TEST);
}
/* Menú del port: congela el juego. Se llama en r_present justo antes de presentar; si hay petición, copia la imagen
   actual y se queda en un bucle propio (dibujar imagen congelada + menú, presentar, leer el mando) hasta cerrar. */
static GLuint congelado;
static void pinta_congelado(void) {
    glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, congelado);
    /* la copia de la pantalla tiene la fila 0 abajo (GL): v = 1 arriba */
    static const float p[12] = { -1, 1, 1, 1, -1, -1, 1, 1, 1, -1, -1, -1 }, uv[12] = { 0, 1, 1, 1, 0, 0, 1, 1, 1, 0, 0, 0 };
    static const uint8_t c[24] = { 255,255,255,255, 255,255,255,255, 255,255,255,255, 255,255,255,255, 255,255,255,255, 255,255,255,255 };
    glDisable(GL_BLEND);
    glVertexPointer(2, GL_FLOAT, 0, p); glTexCoordPointer(2, GL_FLOAT, 0, uv); glColorPointer(4, GL_UNSIGNED_BYTE, 0, c);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}
void overlay_menu_si_pedido(void) {
    if (!pedido) return;
    pedido = 0;
    if (!listo) init();
    GLboolean sc = glIsEnabled(GL_SCISSOR_TEST); glDisable(GL_SCISSOR_TEST);
    glBindFramebuffer(GL_FRAMEBUFFER, 0); glViewport(0, 0, 960, 544);
    if (!congelado) {
        glGenTextures(1, &congelado); glBindTexture(GL_TEXTURE_2D, congelado);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 960, 544, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    }
    glBindTexture(GL_TEXTURE_2D, congelado); glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 0, 0, 960, 544);
    esa_log("[menu] menú del port abierto (juego congelado)\n");
    abierta = 1; sel = 0; off = 0;
    SceCtrlData pad; unsigned antes = SCE_CTRL_SELECT, b;
    while (abierta) {
        sceCtrlPeekBufferPositive(0, &pad, 1); b = pad.buttons; unsigned pulsa = b & ~antes; antes = b;
        if (abierta == 1) {
            if (pulsa & (SCE_CTRL_UP | SCE_CTRL_DOWN)) sel ^= 1;
            if (pulsa & SCE_CTRL_CROSS) { if (sel == 0) { abierta = 2; off = 0; } else abierta = 0; }
            else if (pulsa & (SCE_CTRL_CIRCLE | SCE_CTRL_SELECT)) abierta = 0;
        } else {
            if (pulsa & SCE_CTRL_DOWN) off++;
            if (pulsa & SCE_CTRL_UP) off--;
            if (pulsa & SCE_CTRL_CIRCLE) abierta = 1;
            else if (pulsa & SCE_CTRL_SELECT) abierta = 0;
        }
        glBindFramebuffer(GL_FRAMEBUFFER, 0); glViewport(0, 0, 960, 544);
        pinta_congelado();
        if (abierta == 1) panel_menu(); else if (abierta == 2) panel_lista();
        vglSwapBuffers(GL_FALSE);
    }
    /* esperar a soltar los botones: que el juego no reciba la Cruz o el Círculo con los que se cerró */
    do { sceCtrlPeekBufferPositive(0, &pad, 1); pinta_congelado(); vglSwapBuffers(GL_FALSE); } while (pad.buttons & ~(unsigned)0x10000);
    pinta_congelado();                              /* el frame que presenta r_present: el juego, sin menú */
    esa_log("[menu] menú del port cerrado\n");
    if (sc) glEnable(GL_SCISSOR_TEST);
}
