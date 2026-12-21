#!/bin/bash
# UN SOLO COMANDO: de la carpeta de tu copia legal del juego a tu VPK personal (WSL/Linux, en ~/esa).
#   tools/construir.sh "/ruta/a/la/carpeta/del/juego" [--solo-comprobar]
# Comprueba la carpeta y las herramientas, traduce el .exe a C (preparar_esa.sh), compila y empaqueta (build_vita.sh) y te dice
# qué copiar a la Vita. Los DATOS del juego no se convierten aqui: se copian tal cual y los decodifica la Vita al arrancar.
set -e
CARPETA=${1:?uso: construir.sh "/ruta/a/la/carpeta/del/juego" [--solo-comprobar]}
P=$(cd "$(dirname "${BASH_SOURCE[0]:-$0}")/.." && pwd); T=$P/tools
SHA_OK=bebe4878a0a0afa32e17cf0453ea87847231f2d0d40244fd8a4fa73b4548318c     # Steam, App 350070, build 21659272
fallo() { echo "ERROR: $*"; exit 1; }
EXE="$CARPETA/Environmental Station Alpha.exe"
echo "== 1. Comprobando tu copia del juego"
[ -f "$EXE" ] || fallo "no encuentro 'Environmental Station Alpha.exe' en: $CARPETA"
[ -f "$CARPETA/Assets.dat" ] || fallo "falta Assets.dat en $CARPETA"
[ -d "$CARPETA/Data" ] || fallo "falta la carpeta Data en $CARPETA"
SHA=$(sha256sum "$EXE" | cut -d' ' -f1)
if [ "$SHA" != "$SHA_OK" ]; then
  echo "   el .exe no es la version probada (build 21659272): SHA-256 $SHA"
  [ -n "$ESA_FORZAR" ] || fallo "con otra version el traductor puede fallar o salir un juego roto. Para intentarlo igualmente: ESA_FORZAR=1 tools/construir.sh ..."
  echo "   ESA_FORZAR=1: sigo bajo tu responsabilidad"
else echo "   .exe: version 21659272 de Steam (SHA-256 correcto)"; fi
echo "   Assets.dat $(du -h "$CARPETA/Assets.dat" | cut -f1), Data/ $(ls "$CARPETA/Data" | wc -l) archivos"
echo "== 2. Comprobando las herramientas"
for c in objdump python3 unzip; do command -v $c >/dev/null || fallo "falta '$c' (instalalo: sudo apt install binutils python3 unzip)"; done
[ -x ~/vitasdk/bin/arm-vita-eabi-gcc ] || fallo "falta VitaSDK en ~/vitasdk (ver docs/CONSTRUIR.md)"
LIBRE=$(df -k --output=avail ~ | tail -1); [ "$LIBRE" -gt 1500000 ] || fallo "poco espacio libre en tu carpeta personal (hacen falta ~1,5 GB)"
echo "   objdump, python3, unzip, VitaSDK y espacio: bien"
[ "$2" = "--solo-comprobar" ] && { echo "Todo en orden: ejecuta de nuevo sin --solo-comprobar para construir."; exit 0; }
echo "== 3. Traduciendo el .exe a C (unos minutos; el resultado queda en ~/esa y NO va al repositorio)"
bash $T/preparar_esa.sh "$EXE"
echo "== 4. Compilando y empaquetando (el primer build tarda ~15 min)"
bash $T/build_vita.sh
echo
echo "=============================================================="
echo "LISTO. Tu VPK personal: ~/esa/vita/esa_personal.vpk   (no lo compartas: lleva codigo derivado del juego)"
echo "Copia a la Vita, TAL CUAL y sin convertir nada, en ux0:data/esa/ :"
echo "   Environmental Station Alpha.exe, Assets.dat y la carpeta Data/   (de: $CARPETA)"
echo "Luego instala el VPK. La Vita decodifica sonidos y texturas ella misma al arrancar."
echo "=============================================================="
