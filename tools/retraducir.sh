#!/bin/bash
# Vuelve a traducir el .exe a C en ~/esa/out (WSL) y copia solo los archivos que cambian (para no recompilar todo).
set -e
P=/mnt/c/Users/USUARIO/Proyectos/EnviromentalStationAlphaVita
T=$P/tools; R=$P/runtime
cd ~/esa
grep -o "^SDLN([A-Za-z0-9_]*)" $R/sdl_native.c | sed "s/SDLN(\(.*\))/\1/" | sort > sdln.txt
awk 'NR==FNR{w[$1]=1;next} ($1 in w){print $2"\tSDLN_"$1}' sdln.txt sdlmap.tsv > repl.tsv
cat $T/hooks.tsv $T/crt.tsv >> repl.tsv
rm -rf out_new && python3 $T/x64c.py esa.exe dis.txt,dis_fix.txt funcs.tsv out_new - repl.tsv > translate.log 2>&1
mkdir -p out; n=0
for f in out_new/*; do b=$(basename $f); cmp -s $f out/$b || { cp $f out/$b; n=$((n+1)); echo "cambia $b"; }; done
echo "archivos de C cambiados: $n"
head -3 translate.log
