/* Arnes de PC sin ventana: entradas programadas por variable de entorno ESA_KEYS="ms:boton:dur,...". */
#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>
#include "esa.h"
#include "platform.h"
static int cur[16], prev[16];
static struct { int at, btn, dur; } keys[256]; static int nkeys;
void plat_init(void) {
    const char *k = getenv("ESA_KEYS");
    while (k && *k && nkeys < 256) {
        if (sscanf(k, "%d:%d:%d", &keys[nkeys].at, &keys[nkeys].btn, &keys[nkeys].dur) == 3) nkeys++;
        k = strchr(k, ','); if (k) k++;
    }
}
extern int g_frames;   /* frames presentados (render): ESA_KEYS va por frame si ESA_KEYS_FRAMES=1 */
void plat_poll(void) {
    int t = getenv("ESA_KEYS_FRAMES") ? g_frames : (int)(esa_ticks_us() / 1000);
    for (int i = 0; i < 16; i++) cur[i] = 0;
    for (int i = 0; i < nkeys; i++) if (t >= keys[i].at && t < keys[i].at + keys[i].dur) cur[keys[i].btn & 15] = 1;
}
int plat_button(int b) { return b >= 0 && b < 16 ? cur[b] : 0; }
int plat_axis(int a) { (void)a; return 0; }
int plat_next_button_event(int *btn, int *down) {
    for (int i = 0; i < 16; i++) if (cur[i] != prev[i]) { prev[i] = cur[i]; *btn = i; *down = cur[i]; return 1; }
    return 0;
}
int plat_quit_requested(void) { return 0; }
int esa_det_avanza(uint64_t us);
void plat_sleep_ms(int ms) { if (!esa_det_avanza(ms * 1000ull)) usleep(ms * 1000); }
void overlay_toast(const char *id) { esa_log("[logros] aviso: %s\n", id); }   /* en la Vita, overlay.c */
