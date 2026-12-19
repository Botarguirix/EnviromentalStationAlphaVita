# Environmental Station Alpha PSVITA — Roadmap

Actualizado: 2026-12-18. Leyenda: ✅ verificado EN LA VITA · 🖥️ solo probado en PC · ⬜ pendiente · 🔶 en curso · ⚠️ estimación

Documentos: [VIABILIDAD.md](VIABILIDAD.md) · [TRADUCTOR.md](TRADUCTOR.md) · [RUNTIME.md](RUNTIME.md)

## Qué falta (resumen)

### A. Lo hace Claude
| Punto | Estado |
|---|---|
| Primer VPK de la Vita (vitaGL, mando, audio) | ✅ .67 (18-12): intro, créditos, menú de título, selección de partida y **partida**: diálogo, caminar y cambiar de sala (Y invertida en los FBO corregida) |
| Mando | ✅ modo mando nativo del juego (Chowdren lee `SDL_GameControllerGetButton`): Cruz = saltar/aceptar, Cuadrado = disparar/pasar diálogo, cruceta = mover; configuración por defecto del juego. Emular también teclas lo pasaba a modo teclado e ignoraba el mando: desactivado (depuración: `ux0:data/esa/mando.txt`) |
| Cierre al no encontrar `save/ESA_Settings.txt` | ✅ TRAP en `0x43069e`: `dis_fix.txt` cortaba 11 tramos a mitad de instrucción; `parse_dis` los descarta (14 archivos de C retraducidos) |
| Vsync | ✅ sin espera al refresco el juego iba ~10× más rápido; con `vglWaitVblankStart(GL_TRUE)`: 60,1 fps reales |
| Carga inicial muy larga (~90 s hasta el primer frame) | ✅ **21 s** (antes ~90): `runtime/vorbis_native.c` engancha la carga de sonidos (rva 0x79d50) con stb_vorbis 1.22 nativo; 343 Ogg (74,5 MiB PCM, 36,8 s de CPU) en 3 hilos (núcleos 1–3), barrera en `SDL_CreateWindow`. Queda: ~6 s de texturas (6000) tras crear la ventana ⬜ |
| Sonido distorsionado y a trozos (el usuario lo oyó mal, 18-12) | ✅ **el usuario lo escucha bien en la Vita (18-12)**. **Causa**: Chowdren mezcla todo él mismo y lo manda en una sola voz XAudio2 (44 100 Hz float, buffers de 1024 muestras, 2 en cola) que rellena en `OnBufferEnd`; ese es el **hueco 4** de `IXAudio2VoiceCallback` y el runtime llamaba al 3 (`OnBufferStart`, vacío en el juego): el 77 % de las muestras salía en silencio. Corregido (hueco 4); además mezcla a 44 100 Hz sin remuestrear, `SetOutputMatrix`/`SetChannelVolumes` implementados (el juego no los usa) y bloque de salida de 1024 muestras (la mezcla del juego tiene picos de ~23 ms). En la Vita: 0 muestras sin datos, 0 bloques tarde, 0 recortadas |
| Tirón de ~445 ms al cambiar de escena (intro → créditos) | ⬜ medir qué carga (el registro ya lo marca `[CPU-bound] tirón de carga`, no GPU) |
| **Cambio de sala de 9–12 s** (pantalla negra) | ✅ **0,49 s** (antes 12,3 s): el perfilador señaló rva 0x354d0 (lectura de archivo de Chowdren → `ReadFile`); los `.arr`/`.lar` se leen en trozos de pocos bytes y cada uno era una llamada al sistema. `ReadFile` con búfer de 64 KB para archivos de solo lectura (`runtime/win32.c`). Carga de la primera sala: 9,5 s → 0,74 s |
| Medir en la Vita: fps, ms de lógica y dibujo, RAM/VRAM, carga por núcleo | ✅ intro y menú a **333 MHz**: 60,1 fps reales, trabajo 1,4–2,0 ms por frame, hilo principal 7–13 %, heap 95 MiB (< 381), VRAM de texturas 50 MiB (< 112), audio 0,20 ms por frame. ✅ **primeras salas de la partida**: 60,3 fps, trabajo 11,3–13,0 ms por frame, hilo principal 69–79 %, heap 97,5 MiB, audio 0,22 ms. Margen corto a 333 MHz: salas más cargadas pueden pasar de 16,7 ms |
| Optimizar a 60 fps (estado volátil en r9, superinstrucciones, NEON en copias) | 🔶 18-12, salas lentas a 333 MHz. **Perfilador corregido**: `FVUELVE(f)` tras cada `call` (antes el tiempo tras volver se cargaba a la última función entrada). Punto caliente: **0x6d1d0, "A choca con B" de Chowdren** (54 % en 22-8, ~7300 pruebas de colisión por frame): reescrita en C nativo en `runtime/rapido.c` con el mismo orden de lecturas/escrituras; **verificada en la Vita contra el original** (`verifica.txt`: 20 000 llamadas, 0 diferencias). Prueba de colisión 0x6c690 con rechazo por caja nativo; memset/memmove/memcmp nativos (`crt_native.c`). Resultado: **22-8 24,7 → 41,1 fps** (lógica 40,4 → 24,2 ms) y, con B copiado a un arreglo compacto (rechazo por caja sin fallos de caché; versión exacta si A y B comparten lista), **→ 52,1 fps** (19,1 ms; verificado: 0 diferencias), **9-14 36 → 45**, **26-11 36 → 44**. 0x6ce60 (otra variante, A = una sola lista) también nativa: 140 000 llamadas comparadas, 0 diferencias. Después, el dibujo: `DrawPrimitiveUP` era el 18 % → lotes de sprites (ver H7) |
| Teletransporte y recorrido de salas | ✅ `runtime/trucos.c` (gancho rva 0x2b3680: `global[0..1]` + grupo `0x105be`), `tools/recorrido.sh` (`SOLO_MEDIR=1` para cifras limpias), listado en `docs/SALAS.md`, eventos de escena por sala en `docs/EVENTOS_SALAS.md`. Recorrido 18-12: **254/254 salas cargan** (104 ms típico, máx. 182 ms), sin cierres; 10 GAME OVER al llegar (posición heredada). Pasada limpia (sin agente, 333 MHz, `capturas/vita/recorrido_1417.txt`): mediana **57,6 fps**; 77 salas ✅ a 60, 167 ⚠️ (la mayoría 50–58 fps), 5 muy lentas (22-8 24 fps, 9-14 36, 26-11 36, 7-13 40, 26-15 40). [CPU-bound] lógica traducida en el hilo principal. Siguiente: probar a 444/500 MHz (lo sube el usuario) y perfilar 22-8 |
| Vida del jugador y modo dios | ✅ visto en la Vita (18-12): la vida es el objeto **Contador `[frame+0x3ab0]`** (valor double en `+0xc0`, máximo int en `+0xcc`, 10 al empezar). El daño llama a `Counter::sub` (rva 0x41d890) con `max(1, daño − defensa)`; el HUD copia el valor en el alterable 4 del jugador `[frame+0x2508]` (rva 0x378de0). Poner el contador a 4 → el HUD marca 4; con `dios.txt` → `[dios] vida 4/10 -> 10`. No eran `global[3]/[6]` |
| Pantalla verde oliva (agua/pantano) | ✅ visto en la Vita (18-12, salas 1-10 y 2-16): era el **efecto de distorsión** del agua. El juego dibuja la sala en un destino, la copia con `StretchRect` a una textura de fondo y dibuja encima un rectángulo con su sombreador de píxeles 1 (ps_3_0) que desplaza el fondo según un mapa (las franjas verde oliva). `StretchRect` no hacía nada y los sombreadores se ignoraban: se veía el mapa. Ahora `StretchRect` copia con `glCopyTexSubImage2D` y el sombreador 1 está traducido a GLSL instrucción a instrucción (`render_vgl.c`); el 0 (textura × color) sigue por el camino fijo. 60,3 fps a 500 MHz |
| Salas a revisar a ojo | ⬜ recorridos **manuales** a partir de ahora (decisión del usuario, 18-12). La 0-3 no mata: es una sala especial (laberinto de paredes de ruido) en la que el gancho de eventos deja de llamarse; los otros 9 "game over" del recorrido automático están sin confirmar. Verde oliva: resuelto (efecto de distorsión, ver arriba); ~15 negras, "GAME OVER" invertido en vertical (probable fallo de Y en una superficie). Comparar con el PC |
| Perfilador por muestreo | ✅ `PROF=1 tools/build_vita.sh` (objetos en `~/esa/vita_prof`): `FENTER` guarda la rva de cada función traducida; un hilo en el núcleo 3 la muestrea cada 1 ms y escribe `[perfil] rva:%`. `1` = Present/vsync, `ffe0xxxx` = método COM nativo. Mapear rva con `~/esa/fn.py` y `~/esa/cg.py` |
| Guardar partidas en `ux0:data/esa/save/` y comprobar que cargan | ⬜ |
| Recorrido de salas y pruebas de juego completo (ver 6) | ⬜ |

### B. Necesita al usuario
| Punto | Qué hacer |
|---|---|
| Emparejar la Vita .67 | ✅ hecho el 17-12, con permiso de escritura (ACL) persistente para `ux0:data/esa` |
| Relojes 500/222 MHz | Subirlos con PSVshell. Más calor y posible desgaste |
| Archivos del juego | ✅ subidos con el agente (`tools/deploy.sh --datos`, reanudable con `tools/sube_datos.sh`) |
| Ver la LiveArea | ✅ arte personal (`tools/make_livearea_personal.py`, en `vita/sce_sys_personal/`, fuera de git) visto en la consola |
| `libshacccg.suprx` | Debe estar en `ur0:data/` (vitaGL) |

## Hitos

| # | Hito | Estado |
|---|---|---|
| H1 | Todo el `.exe` traducido a C y compilado para ARM | 🖥️ 17 012 funciones, 1,35 M instrucciones, 0,088 % sin traducir (solo AVX inalcanzable); código ARM ~6 MiB ⚠️ |
| H2 | Traductor verificado instrucción a instrucción | 🖥️ banco de 10 826 pruebas (918 formas) contra la CPU real: **0 diferencias** |
| H3 | Juego traducido corriendo en el PC | 🖥️ arranca la CRT, Chowdren, carga `Assets.dat` (6345 texturas, 50 MiB), crea D3D9 y presenta frames; **mismas llamadas de dibujo por frame que el código original** |
| H4 | Imagen en el PC | 🖥️ créditos, intro y **menú de título** con el código traducido de 32 bits (igual que el original en el frame 3600); escribe `ESA_Settings.txt` (capturas en `capturas/traducido/`) |
| H5 | Audio en el PC | 🖥️ XAudio2 nativo, música de la intro grabada en WAV; mezcla 0,015 ms por frame |
| H6 | Pantalla de título en la Vita | ✅ 18-12, 60 fps a 333 MHz (`capturas/vita/vita5_start1.jpg`) |
| H7 | Partida a 60 fps en la Vita | 🔶 primeras salas a 60,3 fps (333 MHz, 12–13 ms por frame), cambio de sala 0,5 s, mando, diálogo, salto y disparo vistos. Recorrido de 254 salas: mediana 57,6 fps a 333 MHz [CPU-bound]; ver `docs/SALAS.md`. Colisiones en C nativo (0x6d1d0 y 0x6ce60, verificadas contra el original) y **lotes de sprites** en `render_vgl.c` (358 dibujos → 12 llamadas a vitaGL en 22-8; misma imagen): **22-8 24,7 → 58,7 fps**, **9-14 36 → 54,9**, **26-11 36 → 54,5** (sin reloj por dibujo, 3.ª variante de colisión 0x6d600 y "seleccionar todos" 0xf9ff0 nativos; verificado: 6ce60 220 000, 6d1d0 30 000 y 6d600 30 000 llamadas, 0 diferencias), **7-13 40 → 60,4**. En 26-11 los lotes se cortan por textura (96 lotes, 21 texturas casi todas de 8×8). **Atlas probado y descartado** (18-12): 96 → 41 lotes y vitaGL 1,24 → 0,64 ms, pero los fps no cambian (54,2) y cuesta +20 MiB de VRAM, +12 MiB de RAM y picos de 100 ms. Lo que queda en 26-11 (18,2 ms) es lógica traducida repartida (perfil plano: la mayor, la lista de eventos 0x3daab0, 5 %). Falta: 26-11 a 60, relojes altos y volver a medir todas las salas |
| H7b | Salas lentas a 60 fps a **500 MHz** (relojes subidos por el usuario con PSVshell, perfil de ESAV00001) | ✅ 18-12: 22-8 60,2 fps (11,7 ms), 26-11 60,4 (13,4 ms), 9-14 60,3 (12,5 ms), 0 frames perdidos. Falta volver a medir todas las salas a 500 MHz |
| H8 | Juego completo verificado | ⬜ |
| H9 | Traductor optimizado: todas las salas a 60 fps **a 333 MHz** (sin depender de subir relojes) | ⬜ 18-12: perfil plano tras las colisiones nativas (26-11 a 18,2 ms a 333 MHz; objetivo 16,6). Ideas: banderas perezosas (solo calcular zf/sf/cf/of/pf si alguien las lee), registros x86 en variables locales entre llamadas, menos cargas/escrituras de la pila emulada, superinstrucciones para patrones frecuentes, NEON en copias; medir cada cambio con `PROF=1` y el banco `fuzz_x64.py` (0 diferencias) |

## Decisiones y hallazgos
- **El juego no es GameMaker**: Clickteam Fusion 2 convertido a C++ x86-64 con Chowdren. Única ruta 1:1: recompilación estática (ver VIABILIDAD).
- SDL: Chowdren solo usa 66 funciones de 844; se sustituyen por nativas. Dibujo: Direct3D 9 propio de Chowdren → D3D9 falso sobre vitaGL. Un solo par de shaders (posición, color × textura).
- Resolución interna del juego **160×128**; se escala a la pantalla (pillarbox, como en el original).
- Fallos encontrados y corregidos: `rex.W jmp` tratado como trampa; tablas de `switch` sin cota (memset de la CRT); `gs:0x10` absoluto; `lea` con registros de 32 bits; flags de `imul` de 2/3 operandos; desplazamientos de 32 bits con cuenta 0; OF de `rcl/rcr`; cuenta de `psrld xmm` sin saturar; **estado volátil (xmm0-5, rax/r10/r11) compartido entre hilos** → ahora por hilo (r9 en la Vita); x87 del arnés de 32 bits (no afecta a la Vita).

## Herramientas de prueba (no tirarlas: serán el menú de trucos)
- `tools/build_pc.sh` (arnés 32 bits), `tools/build_pc64.sh` (modo híbrido: código original o traducido por función, `ESA_NATIVE=all|rva,...`), `tools/crash.sh`, `tools/fuzz_x64.py` (banco de instrucciones).
- Archivos de control en `ux0:data/esa/` (`runtime/trucos.c`; nombre `base.txt` o `base_<sufijo>.txt`, gana el mayor): `warp` ("X Y"), `tour` (recorrido, `tools/recorrido.sh`), `dios` (vida fija), `vida` (registra cambios de alterables/globales; `PON k v f` escribe un alterable del jugador, `CONT v f` la vida), `globales`, `mando`, `verifica` (compara las funciones nativas de `rapido.c` con el original en cada llamada). **Quitarlos tras usarlos**: el registro por frame falsea las medidas.
- Variables: `ESA_SHOT=frame,...`, `ESA_SHOT_EVERY=N` (PNG), `ESA_WAV=ruta`, `ESA_D3DLOG=1`, `ESA_IOLOG=1`, `ESA_KEYS="ms:boton:dur,..."`.
