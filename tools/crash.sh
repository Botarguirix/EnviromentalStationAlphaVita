#!/bin/bash
# Ejecuta el arnes, y si falla: pila simbolizada, linea de C y x86 de alrededor. Uso: crash.sh [segundos]
cd ~/esa/pc
timeout ${1:-30} ./esa_pc > run.txt 2>&1; rc=$?
echo "RC=$rc"
grep -v "aviso\] \(LoadLibrary\|GetProcAddress\)" run.txt | grep -v "^\./esa_pc\|libc.so\|linux-gate" | tail -12
grep -o "(+0x[0-9a-f]*)" run.txt | tr -d "()+" | head -8 | addr2line -f -e esa_pc | paste - - | head -8 > bt.txt
cat bt.txt
l=$(sed -n 2p bt.txt | awk '{print $2}' | sed "s/ (.*//")
f=$(echo $l | cut -d: -f1); n=$(echo $l | cut -d: -f2)
if [ -f "$f" ]; then
  echo "--- C $f:$n"; sed -n "$((n-6)),$((n+1))p" "$f"
  lab=$(head -n $n "$f" | grep -o "^L_[0-9a-f]*" | tail -1 | cut -c3-)
  [ -n "$lab" ] && { echo "--- x86 desde 0x$lab"; grep -A10 "^   14$(printf %07x 0x$lab):" ../dis.txt; }
fi
