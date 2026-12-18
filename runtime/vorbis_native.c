/* Decodificacion nativa (ARM) de los sonidos Ogg del juego, repartida en los nucleos 1-3.
 * Chowdren carga cada sonido con la funcion de rva 0x79d50:
 *   SoundData *load(SoundData *out, const void *data, int tipo, size_t tam)   tipo 1 = WAV, 2 = Ogg
 *   out: +0 short *muestras (new[]), +8 u32 total de shorts, +0xc u32 frecuencia, +0x10 u32 canales (1..2)
 * El original usa stb_vorbis traducido desde x86-64: ~85 s de arranque en la Vita para 344 sonidos.
 * Aqui el mismo stb_vorbis (v1.22, dominio publico) compilado para ARM:
 *  - En el hilo del juego solo se abre el Ogg (cabeceras y longitud) y se reserva el bufer final.
 *  - La decodificacion va a 3 hilos (nucleos 1, 2 y 3); el hilo del juego tambien ayuda al llegar a la barrera.
 *  - Barrera en SDL_CreateWindow (vorbis_esperar_todo): ningun sonido suena antes de crear la ventana.
 *    Los sonidos que se carguen despues se decodifican en el acto (como el original), nunca a medias.
 * El bufer sale de malloc, el mismo monton que usa el juego (HeapAlloc -> malloc en win32.c): su delete[] lo libera. */
#include <stdlib.h>
#include <string.h>
#include "esa.h"
#include "protos.h"
#ifdef __vita__
#include <psp2/kernel/threadmgr.h>
#endif

#define STB_VORBIS_NO_STDIO
#define STB_VORBIS_NO_PUSHDATA_API
#include "third_party/stb_vorbis.c"

typedef struct { stb_vorbis *v; unsigned char *ogg; short *buf; int ch; uint32_t frames; } job_t;
#define MAXJOBS 2048
static job_t jobs[MAXJOBS];
static volatile int n_jobs, next_job, done_jobs, async_on = 1, workers_ok;
static uint64_t t_main_us, t_dec_us_total; static int n_sonidos, n_async; static uint64_t shorts_total;
#ifdef __vita__
static SceUID sem;
#endif

static void run_job(job_t *j) {
    uint64_t t0 = esa_ticks_us();
    int got = stb_vorbis_get_samples_short_interleaved(j->v, j->ch, j->buf, (int)(j->frames * j->ch));
    if (got < 0) got = 0;
    if ((uint32_t)got < j->frames) memset(j->buf + (size_t)got * j->ch, 0, (size_t)(j->frames - got) * j->ch * 2);
    stb_vorbis_close(j->v); free(j->ogg);
    __atomic_fetch_add(&t_dec_us_total, esa_ticks_us() - t0, __ATOMIC_RELAXED);
}
static int take_and_run(void) {
    int i = __atomic_fetch_add(&next_job, 1, __ATOMIC_ACQ_REL);
    if (i >= __atomic_load_n(&n_jobs, __ATOMIC_ACQUIRE)) return 0;
    run_job(&jobs[i]); __atomic_fetch_add(&done_jobs, 1, __ATOMIC_RELEASE); return 1;
}
#ifdef __vita__
static int worker(SceSize a, void *p) {
    (void)a; (void)p;
    for (;;) { sceKernelWaitSema(sem, 1, NULL); take_and_run(); }
    return 0;
}
static void start_workers(void) {
    sem = sceKernelCreateSema("esa_vorbis", 0, 0, MAXJOBS, NULL);
    static const int mask[3] = { 0x20000, 0x40000, 0x80000 };   /* nucleos de usuario 1, 2 y 3 */
    for (int k = 0; k < 3; k++) {
        SceUID t = sceKernelCreateThread("esa_vorbis", worker, 0x10000100, 0x40000, 0, mask[k], NULL);
        if (t >= 0 && sceKernelStartThread(t, 0, NULL) >= 0) workers_ok++;
    }
    esa_log("[vorbis] %d hilos de decodificacion en los nucleos 1-3\n", workers_ok);
}
#endif

void vorbis_esperar_todo(void) {
    if (!async_on) return;
    uint64_t t0 = esa_ticks_us();
    while (take_and_run()) {}                           /* el hilo del juego ayuda */
    while (__atomic_load_n(&done_jobs, __ATOMIC_ACQUIRE) < n_jobs)
#ifdef __vita__
        sceKernelDelayThread(1000);
#else
        ;
#endif
    async_on = 0;
    esa_log("[vorbis] barrera: %d sonidos en paralelo listos; espera del hilo principal %.2f s; "
            "decodificacion %.2f s de CPU repartida en %d hilos + el principal\n",
            n_async, (esa_ticks_us() - t0) / 1e6, t_dec_us_total / 1e6, workers_ok);
}

uint64_t HOOK_sound_load(uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, uint32_t sp) {
    if ((uint32_t)r8 != 2) return F_79d50_orig(rcx, rdx, r8, r9, sp);
    uint32_t out = (uint32_t)rcx;
    uint64_t t0 = esa_ticks_us();
#ifdef __vita__
    if (async_on && !workers_ok && !sem) start_workers();
#endif
    int err = 0, n = (int)r9;
    unsigned char *ogg = malloc(n ? n : 1);              /* copia: el juego puede liberar su bufer al volver */
    if (ogg) memcpy(ogg, PTR(rdx), n);
    stb_vorbis *v = ogg ? stb_vorbis_open_memory(ogg, n, &err, NULL) : NULL;
    if (!v) {
        esa_log("[vorbis] stb_vorbis_open_memory fallo (error %d, %u bytes): sonido mudo\n", err, (unsigned)r9);
        free(ogg); short *b = malloc(2); if (b) b[0] = 0;
        S64(out, (uint32_t)(uintptr_t)b); S32(out + 8, 0); S32(out + 0xc, 44100); S32(out + 0x10, 1);
        return out;
    }
    stb_vorbis_info in = stb_vorbis_get_info(v);
    int ch = in.channels > 2 ? 2 : (in.channels < 1 ? 1 : in.channels);
    uint32_t frames = stb_vorbis_stream_length_in_samples(v);
    stb_vorbis_seek_start(v);
    short *buf = malloc((size_t)frames * ch * 2 + 2);
    if (!buf) { esa_log("[ERROR] sin memoria para %u muestras de sonido [RAM-bound]\n", frames * ch); frames = 0; buf = malloc(2); }
    S64(out, (uint32_t)(uintptr_t)buf); S32(out + 8, frames * ch);
    S32(out + 0xc, in.sample_rate); S32(out + 0x10, (uint32_t)ch);
    job_t j = { v, ogg, buf, ch, frames };
    n_sonidos++; shorts_total += (uint64_t)frames * ch;
    if (async_on && workers_ok && n_jobs < MAXJOBS) {
        jobs[n_jobs] = j; __atomic_store_n(&n_jobs, n_jobs + 1, __ATOMIC_RELEASE); n_async++;
#ifdef __vita__
        sceKernelSignalSema(sem, 1);
#endif
    } else {
        run_job(&j);
        static int nsync; static uint64_t tsync;
        uint64_t dt = esa_ticks_us() - t0; tsync += dt;
        if (++nsync <= 20 || (nsync % 50) == 0)
            esa_log("[vorbis] sonido cargado en partida n.o %d: %u muestras, %.1f ms (acumulado %.2f s) [CPU-bound: decodificacion Ogg en el hilo principal]\n",
                    nsync, frames * ch, dt / 1000.0, tsync / 1e6);
    }
    t_main_us += esa_ticks_us() - t0;
    if ((n_sonidos % 100) == 0)
        esa_log("[vorbis] %d sonidos, %.1f MiB PCM; hilo principal %.2f s (abrir + %s)\n", n_sonidos,
                shorts_total * 2 / 1048576.0, t_main_us / 1e6, async_on ? "encolar" : "decodificar");
    return out;
}

void vorbis_native_resumen(void) {
    esa_log("[vorbis] total: %d sonidos (%d en paralelo), %.1f MiB PCM; hilo principal %.2f s; decodificacion %.2f s de CPU\n",
            n_sonidos, n_async, shorts_total * 2 / 1048576.0, t_main_us / 1e6, t_dec_us_total / 1e6);
}
