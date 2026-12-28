"""Paquete de la herramienta del VPK personal para adjuntar a cada release (VitaComun 30, 35 y 36).
Uso: haz_paquete.py VERSION   -> build/esa_vita_herramienta_VERSION.zip
Solo entran archivos que git sigue y que estan en esta lista; se niega si ve datos privados o algo del juego."""
import os, re, subprocess, sys, zipfile
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); v = sys.argv[1]
DENTRO = re.compile(r'^(runtime/.*\.(c|h|inc|txt|md)|vita/sce_sys_publico/.*\.(png|xml)|docs/CONSTRUIR\.md|LICENSE|docs/LICENCIA\.md|'
    r'tools/(construir|preparar_esa|retraducir|build_vita|pack_vita)\.sh|tools/(x64\w+|sdlmap|mkicon|livearea_propia)\.py|'
    r'tools/x64rt\.h|tools/(hooks|crt)\.tsv|tools/sdl_procs_2309\.txt)$')
MAL = re.compile(rb'192\.168\.\d+\.\d+|@gmail|[A-Z]:[\\/]Users[\\/]|/home/\w|ghp_\w{20}')
fs = [f for f in subprocess.check_output(['git', 'ls-files', '-z'], cwd=R).decode().split('\0') if DENTRO.match(f)]
os.makedirs(os.path.join(R, 'build'), exist_ok=True); sal = os.path.join(R, 'build', 'esa_vita_herramienta_%s.zip' % v)
with zipfile.ZipFile(sal, 'w', zipfile.ZIP_DEFLATED) as z:
    for f in fs:
        b = open(os.path.join(R, f), 'rb').read()
        if not f.endswith('.png'):
            b = b.replace(b'\r\n', b'\n'); m = MAL.search(b)
            if m: z.close(); os.remove(sal); sys.exit('PARADO: %s contiene %r' % (f, m.group(0)))
        z.writestr('esa_vita_herramienta/' + f, b)
print(len(fs), 'archivos', os.path.getsize(sal), 'bytes', sal)
