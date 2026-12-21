#!/bin/bash
# VPK de la Vita (WSL). Usa el C traducido de ~/esa/out. Uso: build_vita.sh [jobs]
# El VPK lleva codigo derivado del juego: es PERSONAL, no se publica.
set -e
J=${1:-4}
P=$(cd "$(dirname "${BASH_SOURCE[0]:-$0}")/.." && pwd)
T=$P/tools; R=$P/runtime
export VITASDK=$HOME/vitasdk PATH=$HOME/vitasdk/bin:$PATH
cd ~/esa; cmp -s $T/x64rt.h out/x64rt.h || cp $T/x64rt.h out/
# PROF=1: perfilador por muestreo (x64rt.h X64_PROF), objetos aparte en ~/esa/vita_prof
D=vita; [ -n "$PROF" ] && D=vita_prof; [ -n "$TRACE" ] && D=vita_trace   # TRACE=1: anillo de las ultimas funciones (g_trace)
# OPT=-O0 (u otra): optimizacion SOLO del codigo traducido (medir un compilador sencillo); objetos aparte en ~/esa/vita_O0
[ -n "$OPT" ] && D=vita$(echo $OPT | tr -d " -")
mkdir -p $D && cd $D
CF="-O2 -mcpu=cortex-a9 -mthumb -mfpu=neon -mfloat-abi=hard -ffixed-r9 -fno-strict-aliasing -w -I../out -I$R"
[ -n "$PROF" ] && CF="$CF -DX64_PROF"
[ -n "$TRACE" ] && CF="$CF -DX64_TRACE"
CFT="$CF"; [ -n "$OPT" ] && CFT="${CF/-O2/$OPT}"   # codigo traducido; la capa nativa siempre con -O2
ls ../out/*.c | xargs -P $J -I{} sh -c "f=\$(basename {} .c); [ \$f.o -nt {} ] && [ \$f.o -nt ../out/x64rt.h ] || arm-vita-eabi-gcc $CFT -c {} -o \$f.o || echo FALLO {}"
for f in loader win32 sdl_native natives main platform_vita d3d9 render_vgl debug_hooks vorbis_native trucos rapido jit_prueba steam_local overlay xaudio2 audio_out_vita crt_native; do arm-vita-eabi-gcc $CF -c $R/$f.c -o rt_$f.o || { echo FALLO $f; exit 1; }; done
arm-vita-eabi-gcc -Wl,-q -o esa.elf *.o -lvitaGL -lvitashark -lSceShaccCgExt -lmathneon -ltaihen_stub -lSceShaccCg_stub \
  -lSceKernelDmacMgr_stub -lSceIme_stub -lSceAppUtil_stub -lSceDisplay_stub -lSceGxm_stub -lSceCommonDialog_stub \
  -lSceSysmodule_stub -lSceCtrl_stub -lSceTouch_stub -lScePower_stub -lSceAudio_stub -lSceAppMgr_stub -lstdc++ -lpthread -lm -lc
arm-vita-eabi-size esa.elf
vita-elf-create esa.elf esa.velf
vita-make-fself -s -c esa.velf eboot.bin
[ "$D" != vita ] && cp eboot.bin ../vita/eboot.bin
bash $T/pack_vita.sh
