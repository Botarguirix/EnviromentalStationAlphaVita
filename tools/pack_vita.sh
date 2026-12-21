#!/bin/bash
# Empaqueta ~/esa/vita/eboot.bin en esa_personal.vpk (WSL). Lo llama build_vita.sh; también sirve solo para cambiar la LiveArea.
# Arte: ${ARTE_DIR:-vita/sce_sys_publico} (arte que aporta el usuario, tools/make_livearea_publico.py) si existe; si no, el icono propio de mkicon.py.
set -e
P=$(cd "$(dirname "${BASH_SOURCE[0]:-$0}")/.." && pwd)
T=$P/tools; A=${ARTE_DIR:-$P/vita/sce_sys_publico}
export VITASDK=$HOME/vitasdk PATH=$HOME/vitasdk/bin:$PATH
cd ~/esa/vita
rm -rf sce_sys && mkdir -p sce_sys
vita-mksfoex -s TITLE_ID=ESAV00001 -s APP_VER=00.01 -d ATTRIBUTE2=12 "Environmental Station Alpha" sce_sys/param.sfo
if [ -f $A/icon0.png ]; then
  cp -r $A/. sce_sys/
  EXTRA="-a sce_sys/icon0.png=sce_sys/icon0.png -a sce_sys/pic0.png=sce_sys/pic0.png"
  for f in bg.png startup.png template.xml; do EXTRA="$EXTRA -a sce_sys/livearea/contents/$f=sce_sys/livearea/contents/$f"; done
  echo "arte: sce_sys_personal"
else
  python3 $T/mkicon.py sce_sys/icon0.png
  EXTRA="-a sce_sys/icon0.png=sce_sys/icon0.png"
  echo "arte: icono propio"
fi
rm -f esa_personal.vpk
vita-pack-vpk -s sce_sys/param.sfo -b eboot.bin $EXTRA esa_personal.vpk
ls -l esa_personal.vpk eboot.bin; sha256sum esa_personal.vpk
unzip -l esa_personal.vpk | tail -n +4 | head -12
echo VPK_OK
