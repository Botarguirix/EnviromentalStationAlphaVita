#!/bin/bash
# Pulsa botones en la Vita .67 y hace una captura. Uso: pulsa.sh nombre_captura BOTON [BOTON...] (BOTON = START, CROSS, hold_CROSS, ...)
VA=~/wsl-agent-esa67.sh; I=/mnt/c/Users/USUARIO/Proyectos/EnviromentalStationAlphaVita/tools/vita_input
OUT=/mnt/c/Users/USUARIO/Proyectos/EnviromentalStationAlphaVita/capturas/vita
n=$1; shift
for b in "$@"; do f=$I/tap_$b.json; [ -f $f ] || f=$I/$b.json; $VA input submit $f >/dev/null; sleep 0.8; done
sleep 1.5; $VA screen capture --output $OUT/$n.jpg >/dev/null && echo $OUT/$n.jpg
