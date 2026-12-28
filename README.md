# EnviromentalStationAlphaVita
Port del Metroidvania Enviromental Station Alpha - para PSVITA

Investigación y herramientas para jugar a **Environmental Station Alpha** (Hempuli, versión de Steam) en una PS Vita
con la copia legal del propio usuario.

- El juego es Clickteam Fusion convertido a C++ x86-64 por Chowdren. Aquí está el **traductor estático x86-64 → C**
  (`tools/x64c.py`) y la **capa nativa** de la Vita (`runtime/`: D3D9 sobre vitaGL, SDL, mezclador XAudio2, KERNEL32,
  vorbis nativo en varios núcleos).
- **Este repositorio no contiene el juego** (del juego solo está el arte de la LiveArea, en `vita/`): ni el ejecutable, ni sus datos, ni el C traducido (que deriva del
  juego y se genera en local a partir de la copia de cada uno). Por decisión del autor del port, el VPK publicado en el [release](https://github.com/Botarguirix/EnviromentalStationAlphaVita/releases/latest) lleva el código del juego traducido y el arte de la LiveArea, pero **no** sus datos: necesitas tu copia de Steam.
- **Cómo sacar tu VPK personal** desde tu copia legal: más abajo y en [`docs/CONSTRUIR.md`](docs/CONSTRUIR.md).
- Estado, cifras medidas en la Vita y lo que falta: [`docs/ROADMAP.md`](docs/ROADMAP.md).
- Base común de ports: [VitaComun4Claude](https://github.com/Botarguirix/VitaComun4Claude).

## Estado: v1.2.0, jugable
Visto en PS Vita (PCH-1010 y PCH-1001, firmware 3.65 con HENkaku/Ensō): intro, menú, partida, mando, audio, guardado y logros.
Las 254 salas cargan.

| Rendimiento a 333/222 MHz (sin subir relojes) | v1.1.0 | v1.2.0 |
|---|---|---|
| 15 de las 16 salas más lentas | 55,7–58,0 fps | **59,1–60,1 fps** |
| Sala 26-11 (la más lenta) | 43 fps | **46–47 fps** |

**Sin comprobar:** el juego completo de principio a fin, y las 254 salas con esta versión. La v1.2.0 se ha medido recorriendo
salas de forma automática; todavía no se ha jugado una partida larga a mano con ella.

## Qué necesitas
- Tu copia legal de Steam (App 350070, **build 21659272**). SHA-256 de `Environmental Station Alpha.exe`:
  `bebe4878a0a0afa32e17cf0453ea87847231f2d0d40244fd8a4fa73b4548318c`
- Una PS Vita con HENkaku/Ensō, `libshacccg.suprx` en `ur0:data/` y los plugins DMR y CapUnlocker (es como se ha probado).

## Los dos VPK
| | VPK del release | Tu VPK personal |
|---|---|---|
| Cómo se consigue | `esa_vita_v1.2.0.vpk`, ya hecho | Lo haces en tu PC con `esa_vita_herramienta_v1.2.0.zip` |
| Código del juego | Traducido y compilado | Traducido de **tu** `.exe`; mismo resultado y mismo rendimiento |
| Imágenes de la LiveArea | Las de este repositorio | Las de este repositorio o las tuyas |
| Datos del juego (`.exe`, `Assets.dat`, `Data/`) | **No los lleva** | **No los lleva** |

Los dos están en el [último release](https://github.com/Botarguirix/EnviromentalStationAlphaVita/releases/latest).

## Cómo jugarlo
1. Instala el VPK (el del release o el tuyo) con VitaShell.
2. Copia de tu carpeta del juego a `ux0:data/esa/`, tal cual: `Environmental Station Alpha.exe`, `Assets.dat` y la carpeta `Data/`.
3. Abre el juego. Las partidas quedan en `ux0:data/esa/save/`; el registro, en `ux0:data/esa/esa_log.txt`.

Si ya tenías una versión anterior, basta con instalar el VPK nuevo encima.

## Cómo sacar tu VPK personal
Hace falta Linux o WSL (Ubuntu) con [VitaSDK](https://vitasdk.org) y vitaGL; no es un programa de doble clic. Descomprime la herramienta y ejecuta:
```bash
bash tools/construir.sh "/ruta/a/la/carpeta/del/juego" --solo-comprobar            # mira si está todo
bash tools/construir.sh "/ruta/a/la/carpeta/del/juego"                             # de 15 min a más de 1 hora, según el PC
bash tools/construir.sh "/ruta/a/la/carpeta/del/juego" --imagenes "/tus/imagenes"  # con tu LiveArea
```
Comprueba la versión del juego, traduce, compila, deja el VPK en `build/personal/` y dice qué lleva. En la carpeta de imágenes
puede haber `icono`, `fondo`, `inicio` y `portada` (`.png` o `.jpg`, de cualquier tamaño). El VPK personal no se comparte.

**Controles:** Cruz = saltar / aceptar · Cuadrado = disparar / pasar diálogo · Círculo = usar (guardar en la cabina) · cruceta = mover · START = pausa del juego · **SELECT = menú del port** (logros: cuántos llevas y cuáles; el juego se congela mientras está abierto).

Guía completa con requisitos y solución de problemas: [`docs/CONSTRUIR.md`](docs/CONSTRUIR.md).
