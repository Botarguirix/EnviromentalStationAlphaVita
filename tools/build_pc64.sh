#!/bin/bash
# Modo hibrido de depuracion en PC x86-64 (codigo original + traducido en el mismo proceso). Usa el C de ~/esa/out.
set -e
J=${1:-8}
P=$(cd "$(dirname "${BASH_SOURCE[0]:-$0}")/.." && pwd)
T=$P/tools; R=$P/runtime
cd ~/esa
cmp -s $T/x64rt.h out/x64rt.h || cp $T/x64rt.h out/
mkdir -p pc64 && cd pc64
CF="-O1 -fno-inline -g -no-pie -fno-pie -mcmodel=small -DESA_HOST64 -fno-strict-aliasing -w -I../out -I$R"
ls ../out/*.c | xargs -P $J -I{} sh -c "f=\$(basename {} .c); [ \$f.o -nt {} ] || gcc $CF -c {} -o \$f.o || echo FALLO {}"
for f in loader win32 sdl_native natives main platform_pc debug_hooks d3d9 render_soft xaudio2 audio_out_pc crt_native vorbis_native trucos rapido steam_local; do gcc $CF -c $R/$f.c -o rt_$f.o || echo FALLO $f; done
gcc $CF -fno-omit-frame-pointer -c $R/host64.c -o rt_host64.o || echo FALLO host64
gcc -no-pie -o esa_pc64 *.o -lpthread -lm && echo ENLAZADO
mkdir -p esa_data; G="/mnt/c/Program Files (x86)/Steam/steamapps/common/Environmental Station Alpha"
ln -sf "$G/Assets.dat" esa_data/Assets.dat; ln -sfn "$G/Data" esa_data/Data; cp -f ../esa.exe "esa_data/Environmental Station Alpha.exe"
