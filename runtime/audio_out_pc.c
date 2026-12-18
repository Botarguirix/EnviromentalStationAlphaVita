/* Salida de audio del arnes de PC: hilo a ritmo real; con ESA_WAV=ruta guarda la mezcla en WAV para revisarla. */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <pthread.h>
#include "esa.h"
#include "audio_out.h"
void x64_cpu_init_thread(void);
static void *th(void *p) {
    (void)p; x64_cpu_init_thread(); x64_set_teb(x64_new_teb());
    static int16_t buf[2 * AUDIO_GRAIN]; FILE *w = getenv("ESA_WAV") ? fopen(getenv("ESA_WAV"), "wb") : NULL;
    if (w) fseek(w, 44, SEEK_SET);
    uint64_t next = esa_ticks_us(); long total = 0;
    for (;;) {
        xaudio_mix(buf, AUDIO_GRAIN);
        if (w) { fwrite(buf, 4, AUDIO_GRAIN, w); total += AUDIO_GRAIN * 4; if (total % (AUDIO_RATE * 4) < AUDIO_GRAIN * 4) {
            long pos = ftell(w); fseek(w, 0, SEEK_SET); uint32_t h[11] = { 0x46464952, 36 + total, 0x45564157, 0x20746d66, 16, 0x00020001, AUDIO_RATE, AUDIO_RATE * 4, 0x00100004, 0x61746164, total };
            fwrite(h, 4, 11, w); fseek(w, pos, SEEK_SET); fflush(w); } }
        next += AUDIO_GRAIN * 1000000ull / AUDIO_RATE;
        int64_t d = (int64_t)(next - esa_ticks_us()); if (d > 0) usleep(d);
    }
    return NULL;
}
void audio_out_start(void) { static int on; if (on++) return; pthread_t t; pthread_create(&t, NULL, th, NULL); }
