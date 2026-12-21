"""Genera runtime/overlay_font.h: atlas de glifos (Latin-1, 32..255) para el aviso y la lista de logros.
Fuente: la que trae Pillow por defecto (Aileron, dominio publico CC0). Celdas de 12x16, 16 columnas x 14 filas."""
import os
from PIL import Image, ImageDraw, ImageFont
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
f = ImageFont.load_default(12)
CW, CH, COLS, ROWS = 12, 16, 16, 14
img = Image.new('L', (CW * COLS, CH * ROWS), 0); d = ImageDraw.Draw(img); anchos = []
for i in range(224):
    c = chr(32 + i)
    x, y = (i % COLS) * CW, (i // COLS) * CH
    d.text((x + 1, y + 1), c, font=f, fill=255)
    anchos.append(max(3, min(CW, int(round(f.getlength(c))) + 1)) if c != ' ' else 4)
    if 127 <= 32 + i < 160: anchos[-1] = 4
data = list(img.getdata())
with open(os.path.join(R, 'runtime', 'overlay_font.h'), 'w', newline='\n') as o:
    o.write('/* generado por tools/make_font_overlay.py (fuente Aileron, CC0) */\n')
    o.write('#define OF_CW %d\n#define OF_CH %d\n#define OF_COLS %d\n#define OF_W %d\n#define OF_H %d\n' % (CW, CH, COLS, CW * COLS, CH * ROWS))
    o.write('static const unsigned char of_ancho[224] = {%s};\n' % ','.join(map(str, anchos)))
    o.write('static const unsigned char of_alfa[%d] = {\n' % len(data))
    for i in range(0, len(data), 32): o.write(','.join(map(str, data[i:i + 32])) + ',\n')
    o.write('};\n')
print('ok', len(data))
