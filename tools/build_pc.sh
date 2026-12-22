#!/bin/bash
# Arnes de PC (WSL, gcc -m32: punteros de 32 bits como en la Vita). Uso: build_pc.sh [jobs] [retraducir=1]
# Para comparar_pc.sh: SRC=out_base DST=pc_base build_pc.sh 6 0   (carpeta de C ya traducido y carpeta de objetos; sin trazas)
set -e
J=${1:-8}
P=$(cd "$(dirname "${BASH_SOURCE[0]:-$0}")/.." && pwd)
T=$P/tools; R=$P/runtime
cd ~/esa
if [ "${2:-1}" = 1 ]; then
  grep -o "^SDLN([A-Za-z0-9_]*)" $R/sdl_native.c | sed "s/SDLN(\(.*\))/\1/" | sort > sdln.txt
  awk 'NR==FNR{w[$1]=1;next} ($1 in w){print $2"\tSDLN_"$1}' sdln.txt sdlmap.tsv > repl.tsv
  cat $T/hooks.tsv $T/crt.tsv >> repl.tsv
  echo "sustituciones SDL: $(wc -l < repl.tsv) de $(wc -l < sdln.txt)"
  rm -rf out_new && python3 $T/x64c.py esa.exe dis.txt,dis_fix.txt funcs.tsv out_new - repl.tsv > translate.log 2>&1
  mkdir -p out; n=0
  for f in out_new/*; do b=$(basename $f); cmp -s $f out/$b || { cp $f out/$b; n=$((n+1)); }; done
  echo "archivos de C cambiados: $n"
  head -3 translate.log
fi
SRC=${SRC:-out}
cmp -s $T/x64rt.h $SRC/x64rt.h || cp $T/x64rt.h $SRC/
mkdir -p ${DST:-pc} && cd ${DST:-pc}
CF="-D_FILE_OFFSET_BITS=64 -m32 -msse2 -mfpmath=sse -O1 -fno-inline -fno-optimize-sibling-calls -g -DX64_TRACE -fno-strict-aliasing -w -I../$SRC -I$R"
[ -n "$DST" ] && CF="-D_FILE_OFFSET_BITS=64 -m32 -msse2 -mfpmath=sse -O1 -g1 -no-pie -fno-pie -fno-strict-aliasing -w -I../$SRC -I$R"
ls ../$SRC/*.c | xargs -P $J -I{} sh -c "f=\$(basename {} .c); [ \$f.o -nt {} ] || gcc $CF -c {} -o \$f.o || echo FALLO {}"
for f in loader win32 sdl_native natives main platform_pc debug_hooks d3d9 render_soft xaudio2 audio_out_pc crt_native vorbis_native trucos rapido steam_local; do gcc $CF -c $R/$f.c -o rt_$f.o || echo FALLO $f; done
gcc -m32 ${DST:+-no-pie} -o esa_pc *.o -lpthread -lm && echo ENLAZADO
