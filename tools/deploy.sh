#!/bin/bash
P=$(cd "$(dirname "${BASH_SOURCE[0]:-$0}")/.." && pwd)
# Despliegue en la Vita .67 con vita-agent (WSL). Uso: deploy.sh [--datos] [--no-launch]
#  --datos: sube tambien la copia del usuario (exe, Assets.dat, Data/) a ux0:data/esa/ (una vez, ~51 MB)
set -e
VA=${ESA_AGENTE:-~/wsl-agent-esa67.sh}   # ESA_AGENTE: lanzador del agente de otra consola
G="/mnt/c/Program Files (x86)/Steam/steamapps/common/Environmental Station Alpha"
VPK=${VPK:-~/esa/vita/esa_personal.vpk}   # build_vita.sh deja siempre aqui el VPK (tambien con PROF=1)
OUT=$P/capturas/vita
mkdir -p $OUT
snap=$($VA system snapshot)
echo "$snap" | grep -o '"ip_address":"[^"]*"\|"foreground":"[^"]*"' || true
# IP esperada: ESA_VITA_IP, o la que tiene configurada el agente de esta consola (no se escribe en el repositorio)
IP=${ESA_VITA_IP:-$(grep -o '"vita_ip": *"[^"]*"' "$(grep -o "vita-agent-config[^\"]*" $VA | head -1 | sed "s|^|$HOME/|")/config.json" 2>/dev/null | cut -d'"' -f4)}
[ -n "$IP" ] && echo "$snap" | grep -q "\"$IP\"" || { echo "ERROR: el agente no responde desde la consola configurada (${IP:-sin IP})"; exit 1; }
pgrep -af vita_agent.py | grep -v $$ | grep -q serve && echo "aviso: hay otro cliente del agente en marcha"
$VA fs mkdir --yes ux0:data/esa || true
$VA fs mkdir --yes ux0:data/esa/save || true
if [ "$1" = "--datos" ]; then
  $VA fs upload --yes --overwrite "$G/Environmental Station Alpha.exe" "ux0:data/esa/Environmental Station Alpha.exe"
  $VA fs upload --yes --overwrite "$G/Assets.dat" ux0:data/esa/Assets.dat
  $VA fs mkdir --yes ux0:data/esa/Data || true
  for f in "$G"/Data/*; do $VA fs upload --yes --overwrite "$f" "ux0:data/esa/Data/$(basename "$f")" >/dev/null; done
  shift
fi
# una subida interrumpida deja un estado en pc/transfers que bloquea las siguientes del mismo archivo: se borra y se reintenta
sub=$($VA fs upload --yes --overwrite $VPK ux0:data/esa_personal.vpk 2>&1) || true
if ! echo "$sub" | grep -q '"verified":true'; then
  st=$(echo "$sub" | grep -o '/[^ ]*/pc/transfers/[0-9a-f]*\.json' | head -1)
  [ -n "$st" ] && { echo "aviso: estado de subida a medias ($st): se borra"; rm -f "$st"; }
  sleep 3; sub=$($VA fs upload --yes --overwrite $VPK ux0:data/esa_personal.vpk 2>&1) || true
fi
echo "$sub" | grep -q '"verified":true' || { echo "ERROR: no se pudo subir el VPK"; echo "$sub" | tail -2; exit 1; }
$VA app close ESAV00001 >/dev/null 2>&1 || true; sleep 2
inst=$($VA app install --yes --timeout 300 ux0:data/esa_personal.vpk 2>&1) || true; echo "$inst" | tail -1
echo "$inst" | grep -q '"installed":true' || { echo "ERROR: la instalacion no se completo (se queda la version anterior)"; exit 1; }
# el 22-12 una instalacion dijo "installed":true y la consola siguio con la version anterior: comprobar el tamaño del eboot
quiere=$(unzip -l $VPK eboot.bin | awk '$4=="eboot.bin"{print $1}')
$VA fs list ux0:app/ESAV00001 2>/dev/null | grep -q "\"name\":\"eboot.bin\"[^}]*\"bytes\":\"\?$quiere\b" || { echo "ERROR: el eboot instalado no mide $quiere bytes (¿version anterior?)"; exit 1; }
[ "$1" = "--no-launch" ] && exit 0
$VA app launch ESAV00001
for t in 20 40 60; do sleep 20; $VA screen capture --output $OUT/vita_${t}s.jpg; done
echo DESPLEGADO
