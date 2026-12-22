#!/bin/bash
# Recorrido de salas en la Vita .67 (WSL). Uso: recorrido.sh [FRAMES] [DESDE] [lista "X Y;X Y;..." | todas]
# Sube ux0:data/esa/tour.txt, lanza el juego, empieza partida (Cruz x5), y mientras dura el recorrido hace una
# captura por sala (capturas/vita/salas/X-Y.jpg). Al final deja las lineas [recorrido] en capturas/vita/recorrido_<hora>.txt
# y mueve el tour_<hora>.txt a pruebas/ (el agente no deja reutilizar una ruta: cada subida lleva sufijo).
P=$(cd "$(dirname "${BASH_SOURCE[0]:-$0}")/.." && pwd); V=${ESA_AGENTE:-$HOME/wsl-agent-esa67.sh}; I=$P/tools/vita_input
F=${1:-300}; D=${2:-0}; L=${3:-todas}
OUT=$P/capturas/vita/salas; mkdir -p $OUT
{ echo "FRAMES $F"; echo "DESDE $D"; if [ "$L" = todas ]; then echo todas; else echo "$L" | tr ';' '\n'; fi; } > /tmp/tour.txt
$V app close ESAV00001 >/dev/null 2>&1; sleep 2
# los archivos de depuracion (globales, warp) escriben o mueven en cada frame y falsean la medida: apartarlos
for f in $($V fs list ux0:data/esa 2>/dev/null | grep -o "\"name\":\"\(globales\|warp\)[^\"]*\.txt\"" | cut -d\" -f4); do
  $V fs move ux0:data/esa/$f ux0:data/esa/pruebas/$f >/dev/null && echo "apartado $f"; done
TN=tour_$(date +%m%d%H%M%S).txt
$V fs upload --yes /tmp/tour.txt ux0:data/esa/$TN | grep -o '"verified":[a-z]*' | tail -1
$V app launch ESAV00001 >/dev/null; sleep 32
for i in 1 2 3 4 5; do $V input submit $I/tap_CROSS.json >/dev/null; sleep 1.5; done
ult=""; fin=0; t0=$(date +%s)
if [ -n "$SOLO_MEDIR" ]; then
  # sin capturas ni lecturas frecuentes: el agente le quita CPU al juego y falsea los fps (58 en vez de 60)
  n0=-1
  while [ $fin = 0 ] && [ $(( $(date +%s) - t0 )) -lt 5400 ]; do
    sleep 60
    $V fs download --live ux0:data/esa/esa_log.txt /tmp/rl.txt >/dev/null 2>&1 || { echo "$(date +%T) no se pudo bajar el log"; continue; }
    n=$(grep -a -c "\] [0-9]*/[0-9]* sala" /tmp/rl.txt); echo "$(date +%T) $n salas medidas"
    grep -a -q "\[recorrido\] fin\|\[fin\]\|TRAP" /tmp/rl.txt && fin=1
    if [ $fin = 0 ] && [ "$n" = "$n0" ]; then
      echo "$(date +%T) atasco: Cruz x6"; for i in 1 2 3 4 5 6; do $V input submit $I/tap_CROSS.json >/dev/null; sleep 2; done
    fi
    n0=$n
  done
fi
while [ $fin = 0 ] && [ $(( $(date +%s) - t0 )) -lt 3600 ]; do
  sleep 3
  $V fs download --live ux0:data/esa/esa_log.txt /tmp/rl.txt >/dev/null 2>&1 || continue
  sala=$(grep -a "\[recorrido\] entra" /tmp/rl.txt | tail -1 | sed 's/.*sala //')
  grep -a -q "\[recorrido\] fin\|\[fin\]\|TRAP" /tmp/rl.txt && fin=1
  if [ -n "$sala" ] && [ "$sala" != "$ult" ]; then
    sleep 2; $V screen capture --output $OUT/$sala.jpg >/dev/null; ult=$sala; tult=$(date +%s)
    echo "$(date +%T) $sala"
  fi
  # sin sala nueva en 45 s: game over o menu. Captura y Cruz x6 para volver a la partida (el recorrido sigue solo)
  if [ -n "$tult" ] && [ $(( $(date +%s) - tult )) -gt 45 ]; then
    $V screen capture --output $OUT/atasco_${ult}_$(date +%H%M%S).jpg >/dev/null
    echo "$(date +%T) atasco en $ult: Cruz x6"
    for i in 1 2 3 4 5 6; do $V input submit $I/tap_CROSS.json >/dev/null; sleep 2; done
    tult=$(date +%s)
  fi
done
R=$P/capturas/vita/recorrido_$(date +%H%M).txt
grep -a "\[recorrido\]\|TRAP\|ERROR\|\[fin\]" /tmp/rl.txt > $R; echo "resumen en $R"
$V fs mkdir --yes ux0:data/esa/pruebas >/dev/null 2>&1; $V fs move --yes ux0:data/esa/$TN ux0:data/esa/pruebas/$TN >/dev/null && echo "$TN movido a pruebas/"
