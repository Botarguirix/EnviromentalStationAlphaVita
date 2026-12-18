# Capa nativa (`runtime/`)

Sustituye a Windows, SDL, Direct3D 9 y XAudio2 debajo del código traducido. Mismo código en la Vita y en el arnés de PC, salvo plataforma, dibujo y salida de audio.

| Archivo | Qué hace |
|---|---|
| `loader.c` | Carga el `.exe` del usuario en `g_image`, reubica, IAT con direcciones falsas, TLS/TEB/PEB falsos, `x64_dispatch`, estado volátil por hilo, FPSCR sin FZ/DN en la Vita |
| `win32.c` | KERNEL32 y lo mínimo de USER32/SHELL32/ole32: memoria, archivos (rutas `C:\ESA\…` y relativas → `ux0:data/esa/`), hilos, secciones críticas, SRW, eventos, TLS, `LoadLibrary`/`GetProcAddress` |
| `sdl_native.c` | Las 66 funciones de SDL que usa Chowdren; un GameController fijo con los botones de la Vita |
| `d3d9.c` | `IDirect3D9`/`IDirect3DDevice9`/texturas/superficies/buffers como objetos COM en memoria del juego |
| `render_soft.c` / `render_vgl.c` | Dibujo: software con capturas PNG (PC) / vitaGL (Vita) |
| `xaudio2.c` + `audio_out_*.c` | XAudio2 2.9 con mezcla propia a 48 kHz; Vita: `sceAudioOut` en un hilo del núcleo 1 |
| `platform_*.c` | Mando, tiempos, heap de 280 MiB, pila de 4 MiB, registro de rendimiento con etiqueta de cuello de botella |
| `host64.c` | Solo PC: modo híbrido código original / traducido |

## Datos en la Vita (`ux0:data/esa/`)
`Environmental Station Alpha.exe`, `Assets.dat`, `Data/` (copia del usuario), `save/` (partidas), `esa_log.txt` (registro).

## Mapeo de botones (por defecto)
Cruz = A, Círculo = B, Cuadrado = X, Triángulo = Y, Select = Back, Start = Start, L/R = hombros, cruceta y stick izquierdo. ⚠️ Sin probar en la consola.
