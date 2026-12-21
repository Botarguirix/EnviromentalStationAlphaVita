/* Plataforma Vita: mando (sceCtrl), tiempos, memoria y registro de rendimiento con etiquetas de cuello de botella. */
#include <stdio.h>
#include <string.h>
#include <malloc.h>
#include <psp2/ctrl.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/power.h>
#include "esa.h"
#include "platform.h"

/* memoria: heap de newlib grande (con DMR hay 381 MiB para la app) y pila principal para el codigo traducido */
int _newlib_heap_size_user = 280 * 1024 * 1024;
unsigned int sceUserMainThreadStackSize = 4 * 1024 * 1024;

static SceCtrlData pad, prevpad;
static int cur[16], prev[16];
static int16_t axes[6];

void plat_init(void) {
    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG_WIDE);
    esa_log("[build] compilado %s %s\n", __DATE__, __TIME__);
    esa_log("[vita] relojes CPU %d MHz, GPU %d MHz, bus %d MHz (objetivo 500/222: los sube el usuario)\n",
            scePowerGetArmClockFrequency(), scePowerGetGpuClockFrequency(), scePowerGetBusClockFrequency());
    { extern void jit_prueba(void); jit_prueba(); }   /* solo con ux0:data/esa/jitprueba*.txt */
}
void plat_poll(void) {
    prevpad = pad;
    sceCtrlPeekBufferPositive(0, &pad, 1);
    uint32_t b = pad.buttons;
    { static uint32_t ult; static int nlog; if (b != ult && nlog < 40) { nlog++; esa_log("[mando] botones Vita 0x%05x\n", (unsigned)b); } ult = b; }
    /* SDL_GameControllerButton: A=0 B=1 X=2 Y=3 BACK=4 GUIDE=5 START=6 LS=7 RS=8 LB=9 RB=10 UP=11 DOWN=12 LEFT=13 RIGHT=14 */
    { extern int overlay_abierto(void); if (overlay_abierto()) b = 0; }   /* con la lista de logros abierta, el juego no recibe botones */
    cur[0] = !!(b & SCE_CTRL_CROSS); cur[1] = !!(b & SCE_CTRL_CIRCLE); cur[2] = !!(b & SCE_CTRL_SQUARE); cur[3] = !!(b & SCE_CTRL_TRIANGLE);
    cur[4] = !!(b & SCE_CTRL_SELECT); cur[6] = !!(b & SCE_CTRL_START); cur[9] = !!(b & SCE_CTRL_LTRIGGER); cur[10] = !!(b & SCE_CTRL_RTRIGGER);
    cur[11] = !!(b & SCE_CTRL_UP); cur[12] = !!(b & SCE_CTRL_DOWN); cur[13] = !!(b & SCE_CTRL_LEFT); cur[14] = !!(b & SCE_CTRL_RIGHT);
    axes[0] = (int16_t)((pad.lx - 128) * 256); axes[1] = (int16_t)((pad.ly - 128) * 256);
    axes[2] = (int16_t)((pad.rx - 128) * 256); axes[3] = (int16_t)((pad.ry - 128) * 256);
    for (int i = 0; i < 4; i++) if (axes[i] > -4000 && axes[i] < 4000) axes[i] = 0;
}
int plat_button(int b) { return b >= 0 && b < 16 ? cur[b] : 0; }
int plat_axis(int a) { return a >= 0 && a < 6 ? axes[a] : 0; }
int plat_next_button_event(int *btn, int *down) {
    for (int i = 0; i < 16; i++) if (cur[i] != prev[i]) { prev[i] = cur[i]; *btn = i; *down = cur[i]; return 1; }
    return 0;
}
int plat_quit_requested(void) { return 0; }
void plat_sleep_ms(int ms) { sceKernelDelayThread(ms * 1000); }

/* registro de rendimiento cada 300 frames, con la causa del limite */
void esa_frame_stats(uint64_t frame_us, uint64_t draw_us, int draws, uint64_t vram) {
    /* frame_us = trabajo del juego (logica + envio de dibujo), sin la espera del vsync.
       Ademas: fps reales (reloj de pared entre informes) y carga del hilo principal (runClocks / tiempo). */
    static uint64_t sum, worst, sumdraw, t0, run0; static int n, over;
    SceKernelThreadInfo ti; ti.size = sizeof(ti);
    static int primera = 1;
    if (primera) { primera = 0; extern void vorbis_native_resumen(void); vorbis_native_resumen();
        esa_log("[arranque] primera imagen a los %.1f s de abrir el juego\n", esa_ticks_us() / 1e6); }
    if (n == 0) { t0 = esa_ticks_us(); if (sceKernelGetThreadInfo(sceKernelGetThreadId(), &ti) >= 0) run0 = ti.runClocks; }
    sum += frame_us; sumdraw += draw_us; if (frame_us > worst) worst = frame_us; if (frame_us > 17500) over++;
    if (++n < 300) return;
    uint64_t wall = esa_ticks_us() - t0; double load = -1;
    if (sceKernelGetThreadInfo(sceKernelGetThreadId(), &ti) >= 0 && wall) load = 100.0 * (ti.runClocks - run0) / wall;
    struct mallinfo mi = mallinfo();
    double avg = sum / (double)n / 1000.0, dr = sumdraw / (double)n / 1000.0, fps = wall ? n * 1e6 / wall : 0;
    const char *bound = avg > 16.9 ? (dr > avg * 0.5 ? "[GPU-bound] envio de dibujo/vitaGL en el hilo principal" : "[CPU-bound] logica del juego traducida en el hilo principal")
                      : worst > 100000 ? "[CPU-bound] tiron de carga (un frame largo cargando escena/recursos), no es la GPU"
                      : fps < 58 ? "[GPU-bound] espera de la GPU o del vsync (el trabajo de CPU cabe en 16,7 ms)" : "[ok] 60 fps con margen";
    esa_log("[perf] %.1f fps reales; trabajo por frame %.2f ms (peor %.2f), dibujo %.2f ms, %d llamadas, %d frames >17,5 ms; "
            "hilo principal (nucleo 0) %.0f %%; RAM heap %.1f MiB, VRAM texturas %.1f MiB %s\n",
            fps, avg, worst / 1000.0, dr, draws, over, load, mi.uordblks / 1048576.0, vram / 1048576.0, bound);
    sum = worst = sumdraw = 0; n = over = 0;
}
