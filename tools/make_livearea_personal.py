"""LiveArea PERSONAL de ESA (arte del juego: solo para el VPK personal, nunca a git ni a un Release).

Uso: python tools/make_livearea_personal.py [carpeta_origen] [carpeta_salida]
  origen (por defecto work/livearea_src): portada.jpg (arte vertical), titulo.png (960x544), dibujo.jpg (arte dibujado),
  fondo.png (opcional: fondo de la LiveArea)
  salida (por defecto vita/sce_sys_personal): icon0.png, pic0.png, livearea/contents/{bg,startup}.png, template.xml
Todas las PNG en modo P con paleta completa de 768 (si no, la instalación falla con 0x8010113D).
"""
import os, sys
from PIL import Image

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = sys.argv[1] if len(sys.argv) > 1 else os.path.join(RAIZ, 'work', 'livearea_src')
DST = sys.argv[2] if len(sys.argv) > 2 else os.path.join(RAIZ, 'vita', 'sce_sys_personal')

TEMPLATE = '''<?xml version="1.0" encoding="utf-8"?>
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
    pal = q.getpalette()[:768]
    q.putpalette(pal + [0] * (768 - len(pal)))
    os.makedirs(os.path.dirname(ruta), exist_ok=True)
    q.save(ruta, optimize=True)
    chk = Image.open(ruta)
    assert chk.mode == 'P' and len(chk.getpalette()) == 768, ruta
    print('%-45s %dx%d' % (os.path.relpath(ruta, DST), *chk.size))


def ajusta(img, caja, tam):
    """Recorta caja (x0, y0, x1, y1) y escala a tam con LANCZOS."""
    return img.crop(caja).resize(tam, Image.LANCZOS)


portada = Image.open(os.path.join(SRC, 'portada.jpg')).convert('RGB')    # 452x678
titulo = Image.open(os.path.join(SRC, 'titulo.png')).convert('RGB')      # 960x544
dibujo = Image.open(os.path.join(SRC, 'dibujo.jpg')).convert('RGB')      # captura de móvil 1080x2340

# Burbuja: cuadrado de la portada con el astronauta y el chorro (la burbuja recorta un círculo)
w, h = portada.size
guarda(ajusta(portada, (int(w * 0.07), int(h * 0.02), int(w * 0.91), int(h * 0.02) + int(w * 0.84)), (128, 128)),
       os.path.join(DST, 'icon0.png'))

# Pantalla de arranque: la imagen de título tal cual
guarda(titulo.resize((960, 544), Image.LANCZOS), os.path.join(DST, 'pic0.png'))

# Fondo 840x500. Si hay fondo.png (arte elegido por el usuario el 20-12-2026: estación flotante y astronauta a la derecha),
# se escala a 500 de alto y se recorta por la IZQUIERDA (espacio vacío) para que la estación y el astronauta queden enteros.
# Si no, el de antes: la imagen de título a 840 de ancho con franjas negras arriba y abajo.
fondo_png = os.path.join(SRC, 'fondo.png')
if os.path.exists(fondo_png):
    fondo = Image.open(fondo_png).convert('RGB')
    ancho = round(fondo.width * 500 / fondo.height)
    esc = fondo.resize((ancho, 500), Image.LANCZOS)
    bg = esc.crop((ancho - 840, 0, ancho, 500)) if ancho >= 840 else esc.resize((840, 500), Image.LANCZOS)
else:
    esc = titulo.resize((840, round(544 * 840 / 960)), Image.LANCZOS)
    bg = Image.new('RGB', (840, 500), titulo.getpixel((480, 2)))
    bg.paste(esc, (0, (500 - esc.height) // 2))
guarda(bg, os.path.join(DST, 'livearea', 'contents', 'bg.png'))

# Puerta 280x158: el dibujo con el logo arriba (el botón Iniciar tapa el 20 % de abajo)
W, H = dibujo.size
ax0, ax1 = int(W * 0.063), int(W * 0.937)          # zona del dibujo dentro de la captura
ay0 = int(H * 0.105)
alto = int((ax1 - ax0) * 158 / 280)
guarda(ajusta(dibujo, (ax0, ay0, ax1, ay0 + alto), (280, 158)), os.path.join(DST, 'livearea', 'contents', 'startup.png'))

with open(os.path.join(DST, 'livearea', 'contents', 'template.xml'), 'w', encoding='utf-8', newline='\n') as f:
    f.write(TEMPLATE)
print('listo en', DST)
