#!/bin/bash
P=$(cd "$(dirname "${BASH_SOURCE[0]:-$0}")/.." && pwd)
# Pulsa botones en la Vita .67 y hace una captura. Uso: pulsa.sh nombre_captura BOTON [BOTON...] (BOTON = START, CROSS, hold_CROSS, ...)
VA=${ESA_AGENTE:-~/wsl-agent-esa67.sh}; I=$P/tools/vita_input
OUT=$P/capturas/vita
n=$1; shift
for b in "$@"; do f=$I/tap_$b.json; [ -f $f ] || f=$I/$b.json; $VA input submit $f >/dev/null; sleep 0.8; done
sleep 1.5; $VA screen capture --output $OUT/$n.jpg >/dev/null && echo $OUT/$n.jpg
