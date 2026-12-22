#!/bin/bash
# Compara dos traducciones en el arnes de PC, sin la Vita: mismo reloj simulado y mismas pulsaciones, y la huella de todo lo
# que el juego manda dibujar debe coincidir frame a frame. Recorre las 254 salas en 3 tramos a la vez.
# JUEGO=1: ademas pulsa mando al azar (misma semilla en las dos) y se queda 400 frames por sala.
# Uso (WSL): comparar_pc.sh DIR_A DIR_B     (carpetas de ~/esa con un esa_pc ya enlazado, p. ej. pc_base pc)
A=${1:?dir A}; B=${2:?dir B}; cd ~/esa
[ -d datos_pc ] || { echo "falta ~/esa/datos_pc (copia de Assets.dat y Data/ de tu juego)"; exit 1; }
K=""; for i in $(seq 200 90 900); do K="$K$i:$(( (i/90)%4==3 ? 6 : 0 )):6,"; done     # hasta entrar en la partida
azar() {   # semilla: mover, saltar y disparar, sin START ni SELECT (botones SDL: 0 cruz, 2 cuadrado, 11-14 cruceta)
  awk -v s=$1 'BEGIN{srand(s); split("0 2 11 12 13 14 14 13 0 2",b," "); for(f=950;f<6900;f+=25) printf "%d:%d:%d,", f, b[1+int(rand()*10)], 5+int(rand()*45)}'
}
corre() {   # exe tramo desde frames
  local d=cmp_pc/$1_$2; rm -rf $d; mkdir -p $d/esa_data/save; cd $d
  ln -s ~/esa/datos_pc/Assets.dat ~/esa/datos_pc/Data esa_data/; ln -s ~/esa/esa.exe "esa_data/Environmental Station Alpha.exe"
  local k="$K"; [ -n "$JUEGO" ] && k="$K$(azar $2)"
  printf "FRAMES $([ -n "$JUEGO" ] && echo 400 || echo 45)\nDESDE $3\ntodas\n" > esa_data/tour.txt
  ESA_DET=1 ESA_HASH=5 ESA_FIN=$4 ESA_KEYS_FRAMES=1 ESA_KEYS="$k" timeout ${TMAX:-170} setarch -R ~/esa/$1/esa_pc > run.txt 2>&1
  echo $? > rc.txt; cd ~/esa
}
for e in $A $B; do for t in 0 1 2; do corre $e $t $((t * 85)) ${FIN:-7200} & done; wait; done
mal=0
for t in 0 1 2; do
  a=cmp_pc/${A}_$t; b=cmp_pc/${B}_$t
  grep -a "huella\]" $a/run.txt > $a/h.txt; grep -a "huella\]" $b/run.txt > $b/h.txt
  n=$(grep -ac "entra " $b/run.txt); c=$(grep -ah "\[cpu\]" $a/run.txt $b/run.txt | grep -o "[0-9.]* ms" | paste -sd" ")
  if [ -s $a/h.txt ] && cmp -s $a/h.txt $b/h.txt; then echo "tramo $t: IGUAL, $(wc -l < $b/h.txt) huellas, $n salas, rc $(cat $a/rc.txt $b/rc.txt | paste -sd/), cpu $c"
  else mal=1; echo "tramo $t: DISTINTO (rc $(cat $a/rc.txt $b/rc.txt | paste -sd/)); primera diferencia:"; diff $a/h.txt $b/h.txt | head -4; grep -a "CRASH\|TRAP" $b/run.txt | head -3; fi
done
exit $mal
