# Environmental Station Alpha → PS Vita

Hablar en **español**. Estado y tareas: `docs/ROADMAP.md` (leerlo primero). Cifras y riesgos: `docs/VIABILIDAD.md`. Traductor: `docs/TRADUCTOR.md`. Capa nativa: `docs/RUNTIME.md`.
Conocimiento común de ports: `..\_VitaComun\conocimiento\00_INDICE.md`.

## Separación entre proyectos
- Este proyecto vive solo en su propia carpeta (la ruta exacta está en `CLAUDE.local.md`, que no se publica). No modificar RivalsVita, Valdis, Momodora ni otros proyectos: de ellos solo se leen documentos.
- Trabajo pesado en WSL, en `~/esa` (disco de WSL, rápido): copia del `.exe`, desensamblado, C traducido y objetos. **Nada de eso entra al repositorio** (deriva del juego).

## Vita
- La consola del proyecto, su IP, la reserva y el agente (`~/wsl-agent-esa<N>.sh`) están en `CLAUDE.local.md` (no se publica). Las demás consolas son de otros proyectos: no tocarlas.
- Una sola sesión de agente a la vez: `pgrep -af vita_agent.py` y `system snapshot` (mirar `ip_address` y `foreground`) antes de nada.

## Reglas del encargo
- Solo la copia legal de Steam (App 350070, buildid 21659272). El C traducido ya no está prohibido en el VPK público (decisión del usuario, 20-12-2026). La LiveArea del VPK público lleva el arte del juego que aportó el usuario (`vita/arte_final`, decisión del usuario, 21-12-2026). Los datos del juego (`.exe`, `Assets.dat`, `Data/`) no se publican. **Excepción a las reglas 30 y 36 de VitaComun** (decisión del usuario, 28-12-2026): ESA mantiene su VPK público aunque lleve código traducido; cada release lleva además la herramienta del VPK personal (`tools/haz_paquete.py`).
- Lo más fiel posible al original; 60 fps; RAM < 381 MiB (DMR), VRAM < 112 MiB, informadas en cada build; audio < 1 ms por frame.
- Relojes 500/222 MHz: los sube el usuario (avisar de calor y desgaste). 4 núcleos con CapUnlocker.
- Logs de rendimiento y error con `[CPU-bound]`/`[GPU-bound]`/`[VMEM-bound]`/`[RAM-bound]`/`[bandwidth-bound]` y la causa.
- Nunca decir "funciona" sin haberlo visto en la Vita; lista ✅/🖥️/⬜ en el roadmap.
- Pedir permiso antes de descargar (nombre, origen, tamaño). No tocar `ur0:tai/config.txt` sin permiso.
- Ghidra está instalado en el PC si hace falta.

## Base común (VitaComun)
- Reglas y prompt de arranque: `../_VitaComun/PROMPT_INICIO.md`; conocimiento: `../_VitaComun/conocimiento/00_INDICE.md` (leer solo lo que aplique). Clon del repo VitaComun4Claude; lo nuevo que sirva a todos se propone allí.
- Herramientas de este proyecto: Chowdren x86-64 → C: `herramientas/recomp_x64/` (aquí, en `tools/`), objdump en WSL, Ghidra si hace falta; VitaSDK + vitaGL; agente `~/wsl-agent-esa67.sh`. Lista general: `../_VitaComun/HERRAMIENTAS.md`.
- Consolas: reservar con `../_VitaComun/herramientas/vita/vita_reserva.sh` y comprobar con `system snapshot` antes de usarla. IP y datos de consolas solo en `../_VitaComun/LOCAL_ESTE_PC.md` (no se publica).
