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
