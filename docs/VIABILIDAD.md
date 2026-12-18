# Environmental Station Alpha → PS Vita · Viabilidad (17-12-2026)

Leyenda: ✅ visto en la consola · 🖥️ medido en PC · ⚠️ estimación sin confirmar.

## Copia analizada (Steam, legal)
- App 350070, buildid 21659272, `C:\Program Files (x86)\Steam\steamapps\common\Environmental Station Alpha`.
- `Environmental Station Alpha.exe` SHA-256 `bebe4878a0a0afa32e17cf0453ea87847231f2d0d40244fd8a4fa73b4548318c`.
- `Assets.dat` SHA-256 `1f08a4acc47b3f9eea1582a3a1baa9ccc5c1ff549feb574c766be08628329f9e` (42,5 MB).
- Sin SteamStub ni DRM: `steam_api64.dll` se carga con `SDL_LoadObject` y es opcional.

## Qué es el juego por dentro 🖥️
| Dato | Valor |
|---|---|
| Motor | Clickteam Multimedia Fusion 2 convertido a C++ con **Chowdren** (no es GameMaker) |
| Ejecutable | PE **x86-64**, `.text` 5,45 MiB, 13 378 funciones raíz + 18 573 fragmentos encadenados + 857 hojas sin `.pdata` |
| Bibliotecas dentro | SDL **2.31.0** (`699cec1`) estática, Lua 5.3.4, stb_vorbis, zlib, CRT de MSVC estática |
| Datos | `Assets.dat` (6836 entradas: imágenes, sonidos, fuentes, shaders) + `Data/*.arr` (254 salas, arrays de Clickteam 80×60×7) + 23 `tileset*.png` |
| Render | **Direct3D 9** propio de Chowdren (`dxvk.dll` o `d3d9.dll` con `LoadLibraryW` + `Direct3DCreate9`) |
| Audio | **XAudio2** (2.9 → 2.8 → 2.7), mezcla de Chowdren; OGG con stb_vorbis |
| Entrada | SDL GameController/Joystick + teclado |
| SDL usada por Chowdren | **66 funciones** (de 844): ventana, eventos, mando, hints, `RWFromFile`, `GetPrefPath`, `LoadObject/LoadFunction` |

## Qué significa
- **No hay bytecode ni eventos de Clickteam que interpretar**: la lógica solo existe como código x86-64.
- Única ruta 1:1: **recompilación estática x86-64 → C → ARM** (como RivalsVita, pero 15 veces menos código: 5,4 MiB frente a 83,7).
- Lo nuevo respecto a Rivals: el `.exe` es de **64 bits**. Solución: los punteros del juego son direcciones de la Vita (32 bits) extendidas a 64; las direcciones se calculan en 32 bits (truncar la suma = sumar truncado). Las estructuras del juego conservan su disposición de 64 bits en memoria; solo cambia el código.
- Capa nativa en la Vita (sustituye a Windows): **SDL (66 funciones)**, **D3D9 → vitaGL**, **XAudio2 → sceAudioOut**, XInput/SDL → `sceCtrl`, `KERNEL32` (archivos, memoria, hilos, sincronización) → SceLibKernel/newlib.

## Ruta de render: vitaGL (con D3D9 falso encima)
- El original dibuja sprites 2D por lotes con D3D9. Se implementa un `IDirect3DDevice9` falso sobre vitaGL (texturas, render targets, estados de mezcla, dibujo por lotes).
- Shaders: bytecode de D3D9 (SM2/3) de `Assets.dat`. Se identifican por huella y se sustituyen por shaders Cg escritos a mano (compilados con `libshacccg.suprx`, en caché). ⚠️ número de shaders sin contar.
- vkvita no aplica (el origen no es Vulkan ni SDL3 GPU; además es GPL-3.0). sceGxm nativo solo si las mediciones muestran que vitaGL no cabe en el frame.

## Riesgos con números ⚠️
| Recurso | Riesgo |
|---|---|
| **CPU** [CPU-bound] | El código traducido hace aritmética de 64 bits en una CPU de 32 (pares de registros) y lleva el estado de flags de x86. Rivals (GameMaker YYC, mucho más pesado) va a 8–24 fps tras semanas. ESA es un juego de 2015 muy ligero (resolución interna baja, pocos objetos): margen mucho mayor, **sin medir todavía** |
| **RAM** [RAM-bound] | Código ARM estimado ~×1,5 del x86 → **~8–12 MiB** ⚠️ (Rivals: 92 MiB). Imagen del juego en memoria 9 MiB. Assets 42 MB: caben enteros si hiciera falta |
| **VRAM** [VMEM-bound] | Sin medir; las texturas de un juego de 2015 a baja resolución caben con holgura ⚠️ |
| Ancho de banda | Bajo: 2D, pocos shaders |

## Requisitos que no son del juego
- Relojes recomendados **500 MHz CPU / 222 MHz GPU**: los sube el usuario con PSVshell (más calor; puede acortar la vida del hardware).
- `libshacccg.suprx` descifrado en `ur0:data/` (para vitaGL).
- Cada usuario genera su build con su propio `.exe` (el C traducido deriva del juego: no se publica).
