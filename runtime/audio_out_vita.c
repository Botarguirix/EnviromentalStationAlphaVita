/* Salida de audio de la Vita: puerto BGM de sceAudioOut a 48 kHz estereo; el hilo bloquea en la salida (ritmo del hardware). */
#include <pthread.h>
#include <psp2/audioout.h>
#include <psp2/kernel/threadmgr.h>
#include "esa.h"
#include "audio_out.h"
void x64_cpu_init_thread(void);
static int port;
static int th(SceSize a, void *p) {
    (void)a; (void)p; x64_cpu_init_thread(); x64_set_teb(x64_new_teb());
    static int16_t buf[2][2 * AUDIO_GRAIN]; int k = 0;
    uint64_t peor = 0; unsigned tarde = 0, n = 0;   /* huecos: la mezcla (con sus llamadas al juego) tarda más que un bloque */
    const uint64_t bloque = AUDIO_GRAIN * 1000000ull / AUDIO_RATE;
    for (;;) {
        uint64_t t0 = esa_ticks_us();
        xaudio_mix(buf[k], AUDIO_GRAIN);
        uint64_t d = esa_ticks_us() - t0; if (d > peor) peor = d; if (d > bloque) tarde++;
        sceAudioOutOutput(port, buf[k]); k ^= 1;
        if (++n % 1000 == 0) {
            esa_log("[audio] salida: peor mezcla %.2f ms (bloque %.2f ms), %u bloques tarde de 1000%s\n", peor / 1000.0, bloque / 1000.0, tarde, tarde ? " [CPU-bound] hueco en el sonido" : " [ok]");
            peor = 0; tarde = 0;
        }
    }
    return 0;
}
void audio_out_start(void) {
    static int on; if (on++) return;
    port = sceAudioOutOpenPort(SCE_AUDIO_OUT_PORT_TYPE_BGM, AUDIO_GRAIN, AUDIO_RATE, SCE_AUDIO_OUT_MODE_STEREO);
    int vol[2] = { SCE_AUDIO_OUT_MAX_VOL, SCE_AUDIO_OUT_MAX_VOL }; sceAudioOutSetVolume(port, SCE_AUDIO_VOLUME_FLAG_L_CH | SCE_AUDIO_VOLUME_FLAG_R_CH, vol);
    /* nucleo 1 (el principal va en el 0): el audio no compite con la logica */
    SceUID t = sceKernelCreateThread("esa_audio", th, 0x40, 0x10000, 0, 0x20000, NULL);
    sceKernelStartThread(t, 0, NULL);
    esa_log("[audio] puerto %d abierto, hilo en el nucleo 1\n", port);
}
