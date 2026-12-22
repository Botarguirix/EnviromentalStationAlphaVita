#!/bin/bash
# Sube a ux0:data/esa/Data/ los archivos de Data/ que falten o tengan otro tamaño (WSL). Reanudable.
VA=${ESA_AGENTE:-~/wsl-agent-esa67.sh}   # ESA_AGENTE: lanzador del agente de otra consola
G="/mnt/c/Program Files (x86)/Steam/steamapps/common/Environmental Station Alpha/Data"
remoto=$($VA fs list ux0:data/esa/Data 2>/dev/null | python3 -c 'import json,sys
d=json.loads(sys.stdin.read().split("\n",1)[0] if False else [l for l in sys.stdin.read().splitlines() if l.startswith("{")][0])
for e in d["result"]["entries"]: print(e["name"], e["bytes"])')
n=0; fallos=0
for f in "$G"/*; do
  b=$(basename "$f"); s=$(stat -c %s "$f")
  echo "$remoto" | grep -qx "$b $s" && continue
  n=$((n+1))
  out=$($VA fs upload --yes --overwrite "$f" "ux0:data/esa/Data/$b" 2>&1 | grep -v progress | tail -1)
  echo "$out" | grep -q '"complete":true' && echo "ok $b" || { echo "FALLO $b: $(echo "$out" | cut -c1-250)"; fallos=$((fallos+1)); }
done
echo "subidos $n, fallos $fallos"
