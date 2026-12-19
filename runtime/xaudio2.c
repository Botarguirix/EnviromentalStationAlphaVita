/* XAudio2 (interfaz 2.9) nativo para Chowdren: motor, voz maestra, voces de origen con cola de buffers y
 * llamadas de vuelta al juego (OnBufferEnd...). Mezcla propia a 44,1 kHz estereo s16 en un hilo:
 * Vita -> sceAudioOut; PC -> se descarta (o WAV con ESA_WAV). Objetivo: < 1 ms de CPU por frame de 16,7 ms. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include "esa.h"
#include "audio_out.h"

#define M(name) static uint64_t name(uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, uint32_t sp)
#define MAXV 96
#define MAXQ 64
typedef struct { uint32_t flags, bytes, data, begin, len, loopbeg, looplen, loopcount; uint64_t ctx; } xbuf_t;
typedef struct {
    int used, playing, ch, bits, isfloat; uint32_t rate; float vol, ratio; uint32_t guest, cb;
    float mat[2][2], chv[2];   /* SetOutputMatrix (destino x origen) y SetChannelVolumes */
    xbuf_t q[MAXQ]; int qh, qn; double pos; uint64_t samples_played; int ended_pending;
} voice_t;
static voice_t V[MAXV];
static pthread_mutex_t mx = PTHREAD_MUTEX_INITIALIZER;
static uint64_t vt_engine, vt_master, vt_source;
static uint32_t g_engine_cb;
static float master_vol = 1.f;
static uint64_t g_mix_us, g_mix_calls; static unsigned g_hambre;

static voice_t *vof(uint64_t g) { int i = (int)L32((uint32_t)g + 8); return i >= 0 && i < MAXV ? &V[i] : NULL; }

/* llamada a un metodo de un objeto del juego (callback COM sin IUnknown): vtable[slot](this, arg) */
static void guest_cb(uint32_t obj, int slot, uint64_t arg) {
    if (!obj) return;
    uint64_t fn = L64((uint32_t)L64(obj) + 8 * slot);
    static __thread uint32_t stack;
    if (!stack) stack = esa_new_stack(256 * 1024);
    x64_dispatch(fn)(obj, arg, 0, 0, stack - 8);
}

M(e_qi) { UNUSED; return 0x80004002; }
M(e_ref) { UNUSED; return 1; }
M(e_regcb) { UNUSED; g_engine_cb = (uint32_t)rdx; return 0; }
M(e_ok) { UNUSED; return 0; }
M(e_createsource) {
    UNUSED; uint32_t fmt = (uint32_t)r8;
    pthread_mutex_lock(&mx);
    int i; for (i = 0; i < MAXV && V[i].used; i++);
    if (i == MAXV) { pthread_mutex_unlock(&mx); esa_log("[audio] sin voces libres\n"); return 0x80004005; }
    voice_t *v = &V[i]; memset(v, 0, sizeof *v);
    v->used = 1; v->ch = L16(fmt + 2); v->rate = L32(fmt + 4); v->bits = L16(fmt + 14); v->isfloat = L16(fmt) == 3;
    v->vol = 1.f; v->ratio = 1.f; v->cb = (uint32_t)ARG(6);
    v->chv[0] = v->chv[1] = 1.f; v->mat[0][0] = v->mat[1][1] = 1.f; v->mat[0][1] = v->mat[1][0] = v->ch > 1 ? 0.f : 1.f;
    uint32_t g = (uint32_t)(uintptr_t)calloc(1, 32); S64(g, vt_source); S32(g + 8, i); v->guest = g;
    pthread_mutex_unlock(&mx);
    S64((uint32_t)rdx, g);
    static int once; if (once++ < 4) esa_log("[audio] voz %d: %u Hz, %d canales, %d bits%s\n", i, v->rate, v->ch, v->bits, v->isfloat ? " float" : "");
    if (v->cb && once <= 4) {                       /* qué métodos de IXAudio2VoiceCallback implementa el juego */
        uint32_t vt = (uint32_t)L64(v->cb); char b[200]; int o = 0;
        for (int s = 0; s < 7; s++) o += snprintf(b + o, sizeof b - o, " %d:%x", s, (uint32_t)L64(vt + 8 * s) - IMG);
        esa_log("[audio] callback de la voz %d (rva por hueco: 0 PassStart, 1 PassEnd, 2 StreamEnd, 3 BufferStart, 4 BufferEnd, 5 LoopEnd, 6 Error):%s\n", i, b);
    }
    return 0;
}
M(e_createmaster) { UNUSED; uint32_t g = (uint32_t)(uintptr_t)calloc(1, 16); S64(g, vt_master); S64((uint32_t)rdx, g); audio_out_start(); return 0; }
M(e_perf) { UNUSED; memset(PTR(rdx), 0, 64); return 0; }

M(v_ok) { UNUSED; return 0; }
M(v_details) { UNUSED; voice_t *v = vof(rcx); uint32_t d = (uint32_t)rdx; S32(d, 0); S32(d + 4, 0); S32(d + 8, v ? v->ch : 2); S32(d + 12, v ? v->rate : 48000); return 0; }
M(v_setvol) { UNUSED; float f; memcpy(&f, &g_x[1].f[0], 4); voice_t *v = vof(rcx); if (v) v->vol = f; return 0; }
M(m_setvol) { UNUSED; memcpy(&master_vol, &g_x[1].f[0], 4); return 0; }
M(v_getvol) { UNUSED; voice_t *v = vof(rcx); float f = v ? v->vol : 1.f; memcpy(PTR(rdx), &f, 4); return 0; }
M(v_destroy) { UNUSED; voice_t *v = vof(rcx); pthread_mutex_lock(&mx); if (v) v->used = 0; pthread_mutex_unlock(&mx); return 0; }
/* SetChannelVolumes(this, canales, float *vol) y SetOutputMatrix(this, destino, canales origen, canales destino,
   float *matriz, op): Chowdren pone aquí el paneo y parte del volumen de cada sonido. Si se ignoran, todo suena más
   fuerte de la cuenta y la suma satura (se oía distorsionado y con chasquidos). Elemento de la matriz:
   matriz[canales_origen * D + S]. */
static int n_mat_log;
M(v_setchvol) {
    UNUSED; voice_t *v = vof(rcx); uint32_t n = (uint32_t)rdx, p = (uint32_t)r8;
    if (v && p) { for (uint32_t c = 0; c < n && c < 2; c++) { float f; memcpy(&f, PTR(p + 4 * c), 4); v->chv[c] = f; } }
    if (v && n_mat_log++ < 6) esa_log("[audio] SetChannelVolumes voz %d: %u canales, %.3f %.3f\n", (int)(v - V), n, v->chv[0], v->chv[1]);
    return 0;
}
M(v_getchvol) { UNUSED; voice_t *v = vof(rcx); uint32_t n = (uint32_t)rdx, p = (uint32_t)r8; for (uint32_t c = 0; v && p && c < n && c < 2; c++) memcpy(PTR(p + 4 * c), &v->chv[c], 4); return 0; }
M(v_setmatrix) {
    UNUSED; voice_t *v = vof(rcx); uint32_t sc = (uint32_t)r8, dc = (uint32_t)r9, p = (uint32_t)ARG(5);
    if (v && p) {
        for (uint32_t d = 0; d < 2 && d < dc; d++) for (uint32_t s = 0; s < 2 && s < sc; s++) { float f; memcpy(&f, PTR(p + 4 * (sc * d + s)), 4); v->mat[d][s] = f; }
        if (n_mat_log++ < 12) esa_log("[audio] SetOutputMatrix voz %d: %ux%u [%.3f %.3f; %.3f %.3f]\n", (int)(v - V), sc, dc, v->mat[0][0], v->mat[0][1], v->mat[1][0], v->mat[1][1]);
    }
    return 0;
}
M(v_getmatrix) {
    UNUSED; voice_t *v = vof(rcx); uint32_t sc = (uint32_t)r8, dc = (uint32_t)r9, p = (uint32_t)ARG(5);
    for (uint32_t d = 0; v && p && d < dc && d < 2; d++) for (uint32_t s = 0; s < sc && s < 2; s++) memcpy(PTR(p + 4 * (sc * d + s)), &v->mat[d][s], 4);
    return 0;
}
M(s_start) { UNUSED; voice_t *v = vof(rcx); if (v) v->playing = 1; return 0; }
M(s_stop) { UNUSED; voice_t *v = vof(rcx); if (v) v->playing = 0; return 0; }
M(s_submit) {
    UNUSED; voice_t *v = vof(rcx); uint32_t b = (uint32_t)rdx;
    if (!v) return 0x80004005;
    pthread_mutex_lock(&mx);
    if (v->qn >= MAXQ) { pthread_mutex_unlock(&mx); return 0x88960001; }
    xbuf_t *x = &v->q[(v->qh + v->qn) % MAXQ];
    x->flags = L32(b); x->bytes = L32(b + 4); x->data = (uint32_t)L64(b + 8); x->begin = L32(b + 16); x->len = L32(b + 20);
    x->loopbeg = L32(b + 24); x->looplen = L32(b + 28); x->loopcount = L32(b + 32); x->ctx = L64(b + 40);
    if (v->qn == 0) v->pos = x->begin;
    v->qn++;
    { static int nb; if (nb++ < 8) esa_log("[audio] SubmitSourceBuffer voz %d: %u bytes, inicio %u, largo %u, bucle %u, en cola %d\n", (int)(v - V), x->bytes, x->begin, x->len, x->loopcount, v->qn); }
    pthread_mutex_unlock(&mx);
    return 0;
}
M(s_flush) { UNUSED; voice_t *v = vof(rcx); pthread_mutex_lock(&mx); if (v && v->qn > 1) v->qn = 1; pthread_mutex_unlock(&mx); return 0; }
M(s_getstate) {
    UNUSED; voice_t *v = vof(rcx); uint32_t s = (uint32_t)rdx;
    pthread_mutex_lock(&mx);
    S64(s, v && v->qn ? v->q[v->qh].ctx : 0); S32(s + 8, v ? v->qn : 0); S64(s + 16, v ? v->samples_played : 0);
    pthread_mutex_unlock(&mx);
    return 0;
}
M(s_setratio) { UNUSED; voice_t *v = vof(rcx); if (v) { float f; memcpy(&f, &g_x[1].f[0], 4); v->ratio = f; } return 0; }
M(s_getratio) { UNUSED; voice_t *v = vof(rcx); float f = v ? v->ratio : 1.f; memcpy(PTR(rdx), &f, 4); return 0; }
M(s_setrate) { UNUSED; voice_t *v = vof(rcx); if (v) v->rate = (uint32_t)rdx; return 0; }
M(m_chmask) { UNUSED; S32((uint32_t)rdx, 3); return 0; }

uint64_t nat_XAudio2Create(uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, uint32_t sp) {
    UNUSED;
    if (!vt_engine) {
        fn_t e[13] = { e_qi, e_ref, e_ref, e_regcb, e_ok, e_createsource, e_ok, e_createmaster, e_ok, e_ok, e_ok, e_perf, e_ok };
        vt_engine = esa_make_vtbl(e, 13);
        fn_t vv[29];
        for (int i = 0; i < 29; i++) vv[i] = v_ok;
        vv[0] = v_details; vv[12] = v_setvol; vv[13] = v_getvol; vv[14] = v_setchvol; vv[15] = v_getchvol; vv[16] = v_setmatrix; vv[17] = v_getmatrix; vv[18] = v_destroy;
        vv[19] = s_start; vv[20] = s_stop; vv[21] = s_submit; vv[22] = s_flush; vv[25] = s_getstate; vv[26] = s_setratio; vv[27] = s_getratio; vv[28] = s_setrate;
        vt_source = esa_make_vtbl(vv, 29);
        vv[12] = m_setvol; vv[19] = m_chmask;
        vt_master = esa_make_vtbl(vv, 20);
    }
    uint32_t g = (uint32_t)(uintptr_t)calloc(1, 16); S64(g, vt_engine);
    S64((uint32_t)rcx, g);
    esa_log("[audio] XAudio2Create: mezclador propio a %d Hz\n", AUDIO_RATE);
    return 0;
}

/* ---- mezcla: la llama audio_out con bloques de n muestras estereo */
static inline float sample_at(voice_t *v, xbuf_t *x, uint32_t frame, int c) {
    uint32_t idx = frame * v->ch + (v->ch > 1 ? c : 0);
    if (v->bits == 16) { int16_t s; memcpy(&s, PTR(x->data + 2 * idx), 2); return s * (1.f / 32768.f); }
    if (v->isfloat) { float f; memcpy(&f, PTR(x->data + 4 * idx), 4); return f; }
    return (L8(x->data + idx) - 128) * (1.f / 128.f);
}
void xaudio_mix(int16_t *out, int n) {
    uint64_t t0 = esa_ticks_us();
    static float acc[2 * 4096];
    if (n > 4096) n = 4096;
    memset(acc, 0, sizeof(float) * 2 * n);
    uint32_t ended[MAXV * 4]; uint64_t ectx[MAXV * 4]; int nend = 0;
    pthread_mutex_lock(&mx);
    for (int i = 0; i < MAXV; i++) {
        voice_t *v = &V[i];
        if (v->used && v->playing && !v->qn) g_hambre += n;   /* voz en marcha sin datos: silencio (chasquido) */
        if (!v->used || !v->playing || !v->qn) continue;
        double step = (double)v->rate * v->ratio / AUDIO_RATE;
        for (int k = 0; k < n && v->qn; k++) {
            xbuf_t *x = &v->q[v->qh];
            uint32_t frames = x->len ? x->begin + x->len : x->bytes / (v->ch * (v->bits / 8));
            uint32_t f = (uint32_t)v->pos;
            if (f >= frames) {
                if (x->loopcount && x->loopcount != 0) {
                    if (x->loopcount != 255) x->loopcount--;
                    v->pos = x->loopbeg; continue;
                }
                if (nend < MAXV * 4) { ended[nend] = v->cb; ectx[nend++] = x->ctx; }
                v->qh = (v->qh + 1) % MAXQ; v->qn--;
                if (!v->qn) g_hambre += n - k;          /* el resto del bloque sale en silencio */
                if (v->qn) v->pos = v->q[v->qh].begin;
                k--; continue;
            }
            float l = sample_at(v, x, f, 0), r = sample_at(v, x, f, 1);
            float fr = (float)(v->pos - f);          /* entre dos muestras (tono cambiado u otra frecuencia): interpolación lineal */
            if (fr > 0.f && f + 1 < frames) { l += (sample_at(v, x, f + 1, 0) - l) * fr; r += (sample_at(v, x, f + 1, 1) - r) * fr; }
            if (v->ch > 1) { l *= v->chv[0]; r *= v->chv[1]; acc[2 * k] += (v->mat[0][0] * l + v->mat[0][1] * r) * v->vol; acc[2 * k + 1] += (v->mat[1][0] * l + v->mat[1][1] * r) * v->vol; }
            else { l *= v->chv[0]; acc[2 * k] += v->mat[0][0] * l * v->vol; acc[2 * k + 1] += v->mat[1][0] * l * v->vol; }
            v->pos += step; v->samples_played++;
        }
    }
    pthread_mutex_unlock(&mx);
    static unsigned n_rec, n_mues;
    for (int k = 0; k < 2 * n; k++) {
        float s = acc[k] * master_vol * 32767.f;
        if (s > 32767.f || s < -32768.f) n_rec++;
        n_mues++;
        out[k] = s > 32767.f ? 32767 : s < -32768.f ? -32768 : (int16_t)s;
    }
    /* OnBufferEnd es el hueco 4 de IXAudio2VoiceCallback (0 PassStart, 1 PassEnd, 2 StreamEnd, 3 BufferStart, 4 BufferEnd,
       5 LoopEnd, 6 Error). Antes se llamaba al 3 (vacío en el juego): Chowdren solo rellenaba desde su bucle y el 77 %
       de las muestras salía en silencio (se oía distorsionado y a trozos). Fuera del cerrojo: el juego llama a SubmitSourceBuffer. */
    for (int e = 0; e < nend; e++) guest_cb(ended[e], 4, ectx[e]);
    g_mix_us += esa_ticks_us() - t0; g_mix_calls++;
    if (g_mix_calls % 600 == 0) {
        double per_frame = g_mix_us / (double)g_mix_calls * (AUDIO_RATE / 60.0) / n / 1000.0;
        esa_log("[audio] mezcla %.3f ms por frame de juego %s; muestras recortadas %u de %u (%.2f %%), volumen maestro %.3f\n", per_frame, per_frame < 1.0 ? "[ok] < 1 ms" : "[CPU-bound] mezclador por encima de 1 ms",
                n_rec, n_mues, n_mues ? n_rec * 100.0 / n_mues : 0.0, master_vol);
        esa_log("[audio] muestras sin datos (cola vacia): %u%s\n", g_hambre, g_hambre ? " [CPU-bound] hueco: el juego no llego a enviar el siguiente buffer" : " [ok]"); g_hambre = 0;
        n_rec = n_mues = 0;
        g_mix_us = 0; g_mix_calls = 0;
    }
}
