"""LiveArea con tus propias imagenes (la llama construir.sh --imagenes).
Uso: livearea_propia.py CARPETA SALIDA
  icono.png    -> icono de la burbuja (128x128, recorte cuadrado)
  fondo.png    -> fondo de la LiveArea (840x500)
  inicio.png   -> imagen del boton de inicio (280x158)
  portada.png  -> pantalla al abrir el juego (960x544)
Valen .png, .jpg y .jpeg de cualquier tamaño: se recortan al centro. Las que falten se toman de vita/sce_sys_publico.
La Vita exige PNG de 8 bits con paleta completa (si no, la instalacion falla con 0x8010113D): se convierten aqui."""
import os, shutil, sys
from PIL import Image, ImageOps
src, dst = sys.argv[1:3]
base = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'vita', 'sce_sys_publico')
if not os.path.isdir(src): sys.exit('ERROR: no existe la carpeta de imagenes: ' + src)
shutil.rmtree(dst, ignore_errors=True); shutil.copytree(base, dst)
hay = {f.lower(): f for f in os.listdir(src)}; n = 0
for nombre, sal, tam in (('icono', 'icon0.png', (128, 128)), ('fondo', 'livearea/contents/bg.png', (840, 500)),
                         ('inicio', 'livearea/contents/startup.png', (280, 158)), ('portada', 'pic0.png', (960, 544))):
    f = next((hay[nombre + e] for e in ('.png', '.jpg', '.jpeg') if nombre + e in hay), None)
    if not f: print('   %-8s la del repositorio' % nombre); continue
    im = Image.open(os.path.join(src, f)).convert('RGBA'); fondo = Image.new('RGBA', im.size, (0, 0, 0, 255)); fondo.alpha_composite(im)
    q = ImageOps.fit(fondo.convert('RGB'), tam, Image.LANCZOS).quantize(256, method=Image.Quantize.MEDIANCUT)
    pal = q.getpalette()[:768]; q.putpalette(pal + [0] * (768 - len(pal))); q.save(os.path.join(dst, sal), optimize=True)
    c = Image.open(os.path.join(dst, sal)); assert c.mode == 'P' and c.size == tam and len(c.getpalette()) == 768
    n += 1; print('   %-8s tuya (%s)' % (nombre, f))
if not n: sys.exit('ERROR: en %s no hay icono, fondo, inicio ni portada (.png o .jpg)' % src)
