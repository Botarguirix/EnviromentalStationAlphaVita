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
| Opcional: PSVshell para subir los relojes a 500/222 MHz | Con 333 MHz algunas salas bajan de 60 fps ⚠️ más calor y desgaste |
| Opcional: vita-agent o VitaShell/FTP | Copiar archivos e instalar |

La versión del `.exe` con la que se ha probado tiene este SHA-256:
`bebe4878a0a0afa32e17cf0453ea87847231f2d0d40244fd8a4fa73b4548318c`. Con otra versión del juego **el traductor puede fallar**
(las direcciones de la tabla de SDL, `6e22e0` en `tools/preparar_esa.sh`, son de esa versión).

## Pasos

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
- **Construcción desde cero, comprobada (19-12-2026):** en una carpeta limpia (otro `HOME`, misma máquina, mismo `.exe`),
  `preparar_esa.sh` tarda 36 s y produce **los mismos 72 archivos de C**, byte a byte, que el flujo de desarrollo;
  `build_vita.sh` compila y empaqueta en 13 min y da un VPK de 6 707 413 bytes (el de desarrollo, 6 707 388: la diferencia
  es la fecha y la hora que el build graba en el registro). Ese VPK recién construido **no se instaló** en la Vita: el
  código es el mismo que el probado.
- **No probado:** en otro PC, otro sistema (macOS) u otra versión del juego. El juego completo, los jefes y los secretos
  finales no se han jugado todavía en la Vita (ver `ROADMAP.md`, hito H8).
