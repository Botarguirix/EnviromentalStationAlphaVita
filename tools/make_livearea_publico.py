"""LiveArea del VPK publico a partir de vita/arte_final/ (arte que aporta el usuario).
  fondo.png (960x544, sin logo)  -> livearea/contents/bg.png (840x500: escalado a 500 de alto, recortado por la izquierda)
  titulo.png (solo el nombre)    -> livearea/contents/startup.png (280x158)
  icono.png                      -> icon0.png (128x128)
  fondo_logo.png (960x544)       -> pic0.png (960x544)
Salida: vita/sce_sys_publico/. PNG en modo P con paleta de 768 (si no, la instalacion falla con 0x8010113D)."""
import os
from PIL import Image
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
S = os.path.join(R, 'vita', 'arte_final'); D = os.path.join(R, 'vita', 'sce_sys_publico')
TPL = '''<?xml version="1.0" encoding="utf-8"?>
<livearea style="a1" format-ver="01.00" content-rev="1">
  <livearea-background>
    <image>bg.png</image>
  </livearea-background>
  <gate>
    <startup-image>startup.png</startup-image>
  </gate>
</livearea>
'''
def guarda(img, ruta):
    q = img.convert('RGB').quantize(256, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.FLOYDSTEINBERG)
    pal = q.getpalette()[:768]; q.putpalette(pal + [0] * (768 - len(pal)))
    os.makedirs(os.path.dirname(ruta), exist_ok=True); q.save(ruta, optimize=True)
    c = Image.open(ruta); assert c.mode == 'P' and len(c.getpalette()) == 768
    print('%-40s %dx%d' % (os.path.relpath(ruta, D), *c.size))
ab = lambda n: Image.open(os.path.join(S, n)).convert('RGB')
f = ab('fondo.png').resize((882, 500), Image.LANCZOS)
guarda(f.crop((0, 0, 840, 500)), os.path.join(D, 'livearea/contents/bg.png'))
p = ab('portada.png')
# startup.png: solo el nombre del juego (titulo.png) centrado sobre fondo negro de 280x158
t = Image.open(os.path.join(S, 'titulo.png')).convert('RGBA'); w = 250; t = t.resize((w, round(t.height * w / t.width)), Image.LANCZOS)
lienzo = Image.new('RGB', (280, 158), (0, 0, 0)); lienzo.paste(t, ((280 - t.width) // 2, (158 - t.height) // 2), t)
guarda(lienzo, os.path.join(D, 'livearea/contents/startup.png'))
# icon0.png: icono.png (cuadrado recortado por arriba) a 128x128
ic = Image.open(os.path.join(S, 'icono.png')).convert('RGB'); ic = ic.crop((0, ic.height - ic.width, ic.width, ic.height))
guarda(ic.resize((128, 128), Image.LANCZOS), os.path.join(D, 'icon0.png'))
guarda(ab('fondo_logo.png'), os.path.join(D, 'pic0.png'))
open(os.path.join(D, 'livearea/contents/template.xml'), 'w', newline='\n').write(TPL)
