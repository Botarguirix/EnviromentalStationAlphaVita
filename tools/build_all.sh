#!/bin/bash
# Traduce y compila todo el .exe para la Vita (en WSL, en ~/esa). Uso: build_all.sh [jobs]
set -e
J=${1:-4}
T=/mnt/c/Users/USUARIO/Proyectos/EnviromentalStationAlphaVita/tools
R=/mnt/c/Users/USUARIO/Proyectos/EnviromentalStationAlphaVita/runtime
cd ~/esa
python3 $T/x64funcs.py esa.exe dis.txt funcs.tsv
# tramos que el barrido lineal desensamblo mal: otra vez desde su entrada
: > dis_fix.txt
for a in $(cat funcs.tsv.bad); do
  case $a in -*) continue;; esac
  s=$((0x140000000 + 0x$a)); objdump -d -M intel --no-show-raw-insn --start-address=$s --stop-address=$((s + 0x3000)) esa.exe | grep -P "^\s+[0-9a-f]+:\t" >> dis_fix.txt || true
done
python3 $T/x64funcs.py esa.exe dis.txt,dis_fix.txt funcs.tsv
# sustituciones nativas: funciones SDLN_ de runtime/sdl_native.c
grep -o "^SDLN([A-Za-z0-9_]*)" $R/sdl_native.c | sed "s/SDLN(\(.*\))/\1/" | sort > sdln.txt
awk 'NR==FNR{w[$1]=1;next} ($1 in w){print $2"\tSDLN_"$1}' sdln.txt sdlmap.tsv > repl.tsv
echo "sustituciones SDL: $(wc -l < repl.tsv) de $(wc -l < sdln.txt)"
rm -rf out && python3 $T/x64c.py esa.exe dis.txt,dis_fix.txt funcs.tsv out - repl.tsv > translate.log 2>&1
head -5 translate.log
cp $T/x64rt.h out/
export PATH=~/vitasdk/bin:$PATH
cd out
ls *.c | xargs -P $J -I{} sh -c 'arm-vita-eabi-gcc -O2 -mcpu=cortex-a9 -mthumb -mfpu=neon -mfloat-abi=hard -fno-strict-aliasing -w -c {} -o $(basename {} .c).o 2> $(basename {} .c).err || echo FALLO {}'
arm-vita-eabi-size -t *.o | tail -1
