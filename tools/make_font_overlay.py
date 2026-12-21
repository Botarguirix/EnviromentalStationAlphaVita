"""Genera runtime/overlay_font.h: atlas de glifos (Latin-1, 32..255) para el aviso, el menú del port y la lista de logros.
Fuente: Pixelify Sans (SIL OFL 1.1, del paquete de VitaComun: ../_VitaComun/recursos/fuentes; licencia en
runtime/LICENCIA_Pixelify_Sans_OFL.txt). Trae ¡ ¿ ñ y tildes. Celdas de 14x20 (caben las tildes de las mayúsculas).
Uso: make_font_overlay.py [ruta.ttf] [tamaño]"""
import os
from PIL import Image, ImageDraw, ImageFont
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
import sys
TTF = sys.argv[1] if len(sys.argv) > 1 else os.path.join(R, '..', '_VitaComun', 'recursos', 'fuentes', 'Pixelify Sans.ttf')
TAM = int(sys.argv[2]) if len(sys.argv) > 2 else 14
f = ImageFont.truetype(TTF, TAM)
CW, CH, COLS, ROWS = 14, 20, 16, 14
img = Image.new('L', (CW * COLS, CH * ROWS), 0); d = ImageDraw.Draw(img); anchos = []
for i in range(224):
    c = chr(32 + i)
    x, y = (i % COLS) * CW, (i // COLS) * CH
    d.text((x + 1, y + 3), c, font=f, fill=255)   # 3 px arriba para las tildes de las mayúsculas
    anchos.append(max(3, min(CW, int(round(f.getlength(c))) + 1)) if c != ' ' else 4)
    if 127 <= 32 + i < 160: anchos[-1] = 4
data = list(img.getdata())
with open(os.path.join(R, 'runtime', 'overlay_font.h'), 'w', newline='\n') as o:
    o.write('/* generado por tools/make_font_overlay.py: Pixelify Sans, Copyright 2021 The Pixelify Sans Project Authors, SIL OFL 1.1 (runtime/LICENCIA_Pixelify_Sans_OFL.txt) */\n')
    o.write('#define OF_CW %d\n#define OF_CH %d\n#define OF_COLS %d\n#define OF_W %d\n#define OF_H %d\n' % (CW, CH, COLS, CW * COLS, CH * ROWS))
    o.write('static const unsigned char of_ancho[224] = {%s};\n' % ','.join(map(str, anchos)))
    o.write('static const unsigned char of_alfa[%d] = {\n' % len(data))
    for i in range(0, len(data), 32): o.write(','.join(map(str, data[i:i + 32])) + ',\n')
    o.write('};\n')
print('ok', len(data))
