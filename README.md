# EnviromentalStationAlphaVita
Port del Metroidvania Enviromental Station Alpha - para PSVITA

Investigación y herramientas para jugar a **Environmental Station Alpha** (Hempuli, versión de Steam) en una PS Vita
con la copia legal del propio usuario.

- El juego es Clickteam Fusion convertido a C++ x86-64 por Chowdren. Aquí está el **traductor estático x86-64 → C**
  (`tools/x64c.py`) y la **capa nativa** de la Vita (`runtime/`: D3D9 sobre vitaGL, SDL, mezclador XAudio2, KERNEL32,
  vorbis nativo en varios núcleos).
- **Este repositorio no contiene nada del juego**: ni el ejecutable, ni sus datos, ni el C traducido (que deriva del
  juego y se genera en local a partir de la copia de cada uno). El VPK resultante es personal y no se publica.
- **Cómo construir tu VPK** con tu copia legal: [`docs/CONSTRUIR.md`](docs/CONSTRUIR.md) (`tools/preparar_esa.sh` y `tools/build_vita.sh`).
- Estado, cifras medidas en la Vita y lo que falta: [`docs/ROADMAP.md`](docs/ROADMAP.md).
- Base común de ports: [VitaComun4Claude](https://github.com/Botarguirix/VitaComun4Claude).

## Estado: v1.0 jugable
Probado en una PS Vita PCH-1010 (HENkaku/Ensō, firmware 3.65): intro, menú, partida completa, mando, audio y guardado
funcionan; las 254 salas cargan. Rendimiento medido: mediana 57,6 fps a 333 MHz y 60 fps a 500/222 MHz en las salas
medidas (más calor y desgaste con relojes altos). Falta verificar el juego completo y volver a medir todas las salas
(ver [`docs/ROADMAP.md`](docs/ROADMAP.md)).

## Cómo jugarlo (5 pasos)
No hay VPK público: el VPK lleva código derivado del juego, así que **cada persona lo construye con su copia legal**
de Steam (App 350070, build 21659272).
1. Ten en la Vita `libshacccg.suprx` en `ur0:data/`.
2. En el PC (Windows con WSL + VitaSDK): `bash tools/construir.sh "<carpeta del juego>"`. Genera tu VPK personal.
3. Instala ese VPK en la Vita (VitaShell).
4. Copia `Environmental Station Alpha.exe`, `Assets.dat` y `Data/` a `ux0:data/esa/`.
5. Abre el juego. Las partidas quedan en `ux0:data/esa/save/`; el registro, en `ux0:data/esa/esa_log.txt`.

**Controles:** Cruz = saltar / aceptar · Cuadrado = disparar / pasar diálogo · Círculo = usar (guardar en la cabina) · cruceta = mover.

Guía completa con requisitos y solución de problemas: [`docs/CONSTRUIR.md`](docs/CONSTRUIR.md).
