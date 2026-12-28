# Construir tu propio VPK

Este repositorio **no contiene nada del juego** (ni el ejecutable, ni `Assets.dat`, ni `Data/`, ni el C traducido). El VPK que
sale de aquí lleva código derivado del juego, así que es **personal: no se comparte ni se publica**. Cada persona lo
construye a partir de **su copia legal** de *Environmental Station Alpha* (Steam, App 350070, build 21659272).

## Qué necesitas

| Cosa | Para qué |
|---|---|
| Tu copia del juego (`Environmental Station Alpha.exe`, `Assets.dat`, carpeta `Data/`) | El traductor lee el `.exe`; el juego lee los datos en la Vita |
| Linux o **WSL** (Ubuntu) con `binutils` (`objdump`), `python3`, `unzip` | Desensamblar y traducir |
| **VitaSDK** en `~/vitasdk` (instalado con `vdpm`) más estas librerías: `vitaGL`, `vitashark`, `SceShaccCgExt`, `mathneon`, `taihen_stub` | Compilar para ARM y empaquetar el VPK |
| Una **PS Vita con HENkaku / Ensō** (probado en un PCH-1000 con firmware 3.65) y `libshacccg.suprx` en `ur0:data/` | vitaGL compila shaders con él |
| Opcional: PSVshell para subir los relojes a 500/222 MHz | Con 333 MHz la sala 26-11 baja a ~46 fps ⚠️ más calor y desgaste |
| Opcional: vita-agent o VitaShell/FTP | Copiar archivos e instalar |

La versión del `.exe` con la que se ha probado tiene este SHA-256:
`bebe4878a0a0afa32e17cf0453ea87847231f2d0d40244fd8a4fa73b4548318c`. Con otra versión del juego **el traductor puede fallar**
(las direcciones de la tabla de SDL, `6e22e0` en `tools/preparar_esa.sh`, son de esa versión).

## Quién genera qué

| Qué | Quién lo genera | Cuándo | Dónde queda |
|---|---|---|---|
| **El código del juego** (la lógica del `.exe`, traducida a C y compilada para ARM) | **El PC**, con `tools/construir.sh` y **tu** `.exe` | Una vez por cada build | Dentro de **tu VPK personal** (no se comparte) |
| Datos del juego (`Assets.dat`, `Data/`, el propio `.exe`) | **Nadie**: se copian tal cual | Una vez | `ux0:data/esa/` en la Vita |
| Sonido (Ogg → PCM) y texturas | **La Vita**, al arrancar, a partir de `Assets.dat` | Cada arranque (~21 s hasta la primera imagen; sin caché) | La memoria de la consola |
| Partidas y ajustes | El juego | Al guardar | `ux0:data/esa/save/` |

**El único paso en el PC es traducir el código** (decisión del usuario, 20-12-2026); copiar los archivos originales y todo lo demás ocurre en la Vita.

**Importante:** el VPK **no** puede traducir el `.exe` por sí solo en la Vita. Traducir y compilar 17 000 funciones necesita un
compilador (el build completo tarda 13 min en un PC con 8 hilos) y la Vita no lo tiene. Por eso hay **un paso en el PC** y el
VPK sale **personal**. Todo lo demás lo hace la Vita con los archivos originales. Hacer que un VPK genérico y compartible
traduzca el juego en la consola exigiría un recompilador dinámico (JIT) de x86-64 a ARM dentro de la Vita: no existe hoy y el
rendimiento (60 fps con la lógica a ~12 ms por frame) es muy dudoso. Medido el 20-12-2026: la Vita sí ejecuta código generado en el momento (bloques de 16 MiB), pero el código traducido sin optimizar ocupa 59 MB y no arranca; haría falta un recompilador optimizado dentro de la consola (ver `ROADMAP.md`, H10).

## Pasos

**Forma rápida, un solo comando** (comprueba tu carpeta del juego y las herramientas, traduce, compila, empaqueta y te dice qué copiar):

```bash
bash tools/construir.sh "/ruta/a/la/carpeta/del/juego"           # el 1.er build tarda de 15 min a más de 1 hora
bash tools/construir.sh "/ruta/a/la/carpeta/del/juego" --solo-comprobar   # solo mira que todo esté en orden
bash tools/construir.sh "/ruta/a/la/carpeta/del/juego" --imagenes "/tus/imagenes"   # LiveArea con tus imágenes
```

`--imagenes` admite `icono`, `fondo`, `inicio` y `portada` (`.png` o `.jpg`, de cualquier tamaño; necesita Pillow: `sudo apt install python3-pil`).
Las que falten salen del repositorio. El VPK queda en `build/personal/esa_personal.vpk`.

Los mismos pasos, uno a uno:

```bash
# 1. Traducir tu .exe a C en ~/esa (unos minutos; el resultado NO va al repositorio)
bash tools/preparar_esa.sh "/ruta/a/Environmental Station Alpha.exe"

# 2. Compilar para la Vita y empaquetar (el primer build compila ~70 archivos grandes: tarda un rato)
bash tools/build_vita.sh          # deja ~/esa/vita/esa_personal.vpk

# 3. Copiar los datos del juego a la Vita (una vez, ~51 MB) e instalar el VPK
#    A mano, con VitaShell/FTP:  ux0:data/esa/Environmental Station Alpha.exe, Assets.dat y Data/
#    Con vita-agent (ver tools/deploy.sh y tools/sube_datos.sh): bash tools/deploy.sh --datos
```

`tools/build_vita.sh` imprime la RAM y la VRAM de la compilación y el SHA-256 del VPK. Todo el trabajo pesado vive en `~/esa`.
Los scripts usan la carpeta donde está el repositorio (no hay rutas fijas).

## En la Vita
- Los datos van en `ux0:data/esa/`; las partidas, en `ux0:data/esa/save/MMFApplications/` (el mismo formato que el juego de PC).
- Registro de la partida: `ux0:data/esa/esa_log.txt` (empieza con `[build] compilado …` y los relojes; trae etiquetas
  `[CPU-bound]`, `[GPU-bound]`… con el motivo de cualquier bajada de rendimiento).
- Mando: Cruz = saltar / aceptar, Cuadrado = disparar / pasar diálogo, Círculo = usar (guardar en la cabina), cruceta = mover.

## Herramientas de prueba (archivos vacíos o con una línea en `ux0:data/esa/`)
`warp` ("X Y": saltar a una sala), `tour` (recorrer salas, ver `tools/recorrido.sh`), `dios` (vida que no baja), `trazad3d`
(volcar las llamadas D3D9 de un frame y los sombreadores), `verifica` (comparar las funciones nativas con el original).
Detalle en [`ROADMAP.md`](ROADMAP.md) y en el encabezado de `runtime/trucos.c`.

## Qué se ha comprobado y qué no
- **`tools/construir.sh`** (comprobaciones de carpeta, versión y herramientas): probado con la carpeta correcta, con una carpeta equivocada y con un `.exe` de otra versión; el build completo que encadena es el de la prueba de abajo.
- **Construcción desde cero, comprobada (19-12-2026):** en una carpeta limpia (otro `HOME`, misma máquina, mismo `.exe`),
  `preparar_esa.sh` tarda 36 s y produce **los mismos 72 archivos de C**, byte a byte, que el flujo de desarrollo;
  `build_vita.sh` compila y empaqueta en 13 min y da un VPK de 6 707 413 bytes (el de desarrollo, 6 707 388: la diferencia
  es la fecha y la hora que el build graba en el registro). Ese VPK recién construido **no se instaló** en la Vita: el
  código es el mismo que el probado.
- **No probado:** en otro PC, otro sistema (macOS) u otra versión del juego. El juego completo, los jefes y los secretos
  finales no se han jugado todavía en la Vita (ver `ROADMAP.md`, hito H8).
