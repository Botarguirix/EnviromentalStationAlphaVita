#!/bin/bash
# Prepara ~/esa (WSL/Linux) a partir del .exe de TU copia legal del juego: desensamblado, lista de funciones, mapa de SDL y
# traduccion a C (con los ganchos de tools/hooks.tsv y la CRT nativa de tools/crt.tsv). Nada de esto va al repositorio.
# Uso: tools/preparar_esa.sh "/ruta/a/Environmental Station Alpha.exe"
# Despues: tools/build_vita.sh genera ~/esa/vita/esa_personal.vpk (personal: no se publica).
set -e
EXE=${1:?uso: preparar_esa.sh "/ruta/a/Environmental Station Alpha.exe"}
P=$(cd "$(dirname "${BASH_SOURCE[0]:-$0}")/.." && pwd); T=$P/tools
command -v objdump >/dev/null || { echo "falta objdump (binutils)"; exit 1; }
mkdir -p ~/esa && cd ~/esa
cp "$EXE" esa.exe
echo "SHA-256 del .exe: $(sha256sum esa.exe | cut -d' ' -f1)  (el de la version 21659272 de Steam: bebe4878a0a0afa32e17cf0453ea87847231f2d0d40244fd8a4fa73b4548318c)"
objdump -d -M intel --no-show-raw-insn esa.exe > dis.txt
python3 $T/x64funcs.py esa.exe dis.txt funcs.tsv
# tramos que el barrido lineal desensamblo mal: otra vez desde su entrada
: > dis_fix.txt
for a in $(cat funcs.tsv.bad); do
  case $a in -*) continue;; esac
  s=$((0x140000000 + 0x$a)); objdump -d -M intel --no-show-raw-insn --start-address=$s --stop-address=$((s + 0x3000)) esa.exe | grep -P "^\s+[0-9a-f]+:\t" >> dis_fix.txt || true
done
python3 $T/x64funcs.py esa.exe dis.txt,dis_fix.txt funcs.tsv
# nombres de las funciones de SDL (tabla en el rva 0x6e22e0 de la version 21659272 del juego; lista de SDL 2.30.9)
cp $T/sdl_procs_2309.txt .
python3 $T/sdlmap.py esa.exe dis.txt sdl_procs_2309.txt 6e22e0 sdlmap.tsv
mkdir -p out; cp $T/x64rt.h out/
bash $T/retraducir.sh
echo "LISTO: ahora tools/build_vita.sh"
